/*
 * FAT File System
 *
 * Copyright (C) 2019 Diego Gallizioli
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
#include <types_common.h>

#ifndef PATH_MAX
#define PATH_MAX 260
#endif

#include "disk_access.h"
#include "fat_internals.h"
#include "fat_names.h"
#include "fat_print.h"

#define MIN(a,b) ((a < b) ? a : b)

typedef unsigned (*fn_foreach)(const char *name, struct FAT * buffer, unsigned FATEntries);

static inline int diskRead(struct FATVolume *vol, unsigned sec, unsigned numsec, char *buf)
{
	return disk_read(vol->ctx, vol->FirstSector + sec, numsec, buf);
}

static inline int diskWrite(struct FATVolume *vol, unsigned sec, unsigned numsec, char *buf)
{
	return disk_write(vol->ctx, vol->FirstSector + sec, numsec, buf);
}

static inline int diskReadC(struct FATVolume *vol, unsigned sec, char *buf)
{
	return disk_read(vol->ctx, vol->FirstSector + sec, vol->PB.SecPerClus, buf);
}

static inline int diskWriteC(struct FATVolume *vol, unsigned sec, char *buf)
{
	return disk_write(vol->ctx, vol->FirstSector + sec, vol->PB.SecPerClus, buf);
}

/**************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************
 **************************************************************************************************/

#define FAT_EOC     0xFFF8U
#define FAT_BAD     0xFFF7U
#define FAT_UNUSED  0

static inline BOOL FAT_cluster_isEOC(uint16_t FATContent)
{
	return (FATContent >= FAT_EOC) ? TRUE : FALSE;
}

static inline BOOL FAT_cluster_isBAD(uint16_t FATContent)
{
	return (FATContent == FAT_BAD) ? TRUE : FALSE;
}

static inline BOOL FAT_cluster_isFREE(uint16_t FATContent)
{
	return (FATContent == FAT_UNUSED) ? TRUE : FALSE;
}

static inline BOOL FAT_cluster_isReadable(uint16_t FATContent)
{
	return (FAT_cluster_isEOC(FATContent) ||
		FAT_cluster_isBAD(FATContent) || FAT_cluster_isFREE(FATContent)) ? FALSE : TRUE;
}

/*
 * Compute the cluster found at offset bytes from the very first cluster of the
 * directory entry. 
 */
static uint16_t FAT_lookup_FAT_table(struct FATVolume *vol, struct FAT *entry, unsigned offset)
{
	uint16_t cluster = entry->DIR_FstClus;

	offset /= vol->BytesPerCluster;

	while (offset--) {
		cluster = FAT_get_cluster_from_table(vol, cluster);
		if (!FAT_cluster_isReadable(cluster)) {
			break;
		}
	}

	return cluster;
}

/*
 * Search an array of FAT entries for a specific name.
  * return FATEntries if not found
 * return [0, vol->FATEntriesPerSec) if found
 */
static unsigned FAT_search_loop(const char *name, struct FAT *buffer, unsigned FATEntries)
{
	unsigned i = 0;

	for (i = 0; i < FATEntries; i++) {
		if (buffer[i].DIR_Name[0] == DIR_ENTRY_FREE)
			continue;
		if (buffer[i].DIR_Name[0] == DIR_ENTRY_LAST_FREE)
			return FATEntries;
		if (strncmp(buffer[i].DIR_Name, name, DIR_NAMELEN) == 0)
			break;
	}

	return i;
}

/*
 * Search an array of FAT entries for a free entry.
 * return FATEntries if not found.
 * return [0, vol->FATEntriesPerSec) if found.
 */
static unsigned FAT_search_free_loop(const char *name, struct FAT *buffer, unsigned FATEntries)
{
	(void)name;
	unsigned i = 0;

	for (i = 0; i < FATEntries; i++) {
		if ((buffer[i].DIR_Name[0] == DIR_ENTRY_FREE) ||
		    (buffer[i].DIR_Name[0] == DIR_ENTRY_LAST_FREE)) {
			break;
		}
	}

	return i;
}

/*
 * Read a cluster and apply the fn function to each FAT directory entry.
 * return EOK if a record was found, values are set in result
 * return EIO if a read on disk error happened
 * return ENOENT in no entry was found
 */
static int FAT_dir_foreach(struct FATVolume *vol,
			   const char *name,
			   uint16_t cluster,
			   struct FAT_direntry_search_result *result, fn_foreach fn)
{
	unsigned i = 0;
	struct FAT *entry = 0;
	unsigned sector, items;

	items = vol->FATEntriesPerSec * vol->PB.SecPerClus;
	sector = FAT_FSoC(vol, cluster);

	entry = (struct FAT *)vol->buffer;
	if (diskReadC(vol, sector, vol->buffer)) {
		return (EIO);
	}

	i = fn(name, entry, items);

	if (i < items) {
		result->entry = *(entry + i);
		result->sector = sector + i / vol->FATEntriesPerSec;
		result->offset = i % vol->FATEntriesPerSec;
	}

	return (i < items) ? (EOK) : (ENOENT);
}

/*
 * Search for an entry in the file system parsing directory from the root to the final name.
 * If an entry is found, its values are stored in result.
 * returns EOK on success.
 */
static int FAT_search_DIR_entry(struct FATVolume *vol,
				const char *directory, struct FAT_direntry_search_result *result)
{
	char *name;
	size_t dirlen;
	int found = -1;
	int retval;
	uint16_t cluster, contcluster;
	struct FAT_direntry_search_result entryfound;
	struct FAT_split_directory splitdir;

	dirlen = strlen(directory);
	if (!dirlen)
		return (EINVAL);

	if (dirlen > FILENAME_MAX)
		return (ENAMETOOLONG);

	contcluster = cluster = vol->PB.RootClus;

	retval = FAT_parse_directory(directory, dirlen, &splitdir);
	if (retval)
		return (retval);

	name = splitdir.splits;
	while (splitdir.numsplits--) {
		while (!FAT_cluster_isEOC(cluster)) {
			found = FAT_dir_foreach(vol, name, cluster, &entryfound, FAT_search_loop);
			if (!found)
				break;

			cluster = FAT_get_cluster_from_table(vol, cluster);
		}

		if (found) {
			return (ENOENT);
		}

		if ((splitdir.numsplits) && ((entryfound.entry.DIR_Attr & ATTR_DIRECTORY) == 0)) {
			free(splitdir.splits);
			return (ENOENT);
		}

		contcluster = cluster = entryfound.entry.DIR_FstClus;
		name += DIR_NAMELEN;
	}

	free(splitdir.splits);
	entryfound.container = contcluster;
	*result = entryfound;
	return (EOK);
}

/*
 * Read a sector in memory, updates timestamps, update the sector data in memory and then
 * on disk.
 * The sector belongs to a directory.
 * return 0 on success, -1 on error.
 */
static int FAT_write_DIR_entry(struct FATVolume *vol, struct FAT_direntry_search_result *entry)
{
	struct FAT *buf = (struct FAT *)vol->buffer;

	if (diskRead(vol, entry->sector, 1, vol->buffer))
		return (EIO);

	buf[entry->offset] = entry->entry;

	if (diskWrite(vol, entry->sector, 1, vol->buffer))
		return (EIO);

	return (EOK);
}

/*
 * Reads a cluster belonging to a directory and prints to standard output the contents.
 * Data read from disk is assumed to be a directory.
 */
static void FAT_list_cluster(struct FATVolume *vol, uint16_t cluster, struct FAT_statistics *stats)
{
	struct FAT *entry = (struct FAT *)vol->buffer;

	if (!diskReadC(vol, FAT_FSoC(vol, cluster), vol->buffer)) {
		FAT_print_loop(vol, entry);
		FAT_update_statistics(vol, entry, stats);
	}
}

/*
 * Search a directory for allocated entries, return 0 if the directory is void or has only
 * deallocated (deleted) entries, -1 in any other case. 
 */
static int FAT_directory_is_void(struct FATVolume *vol, struct FAT *dir)
{
	uint32_t sector;
	uint16_t cluster;
	unsigned limit = vol->FATEntriesPerSec * vol->PB.SecPerClus;
	struct FAT *entry = (struct FAT *)vol->buffer;

	/* Skip over '.' and '..' entries */
	entry += 2;
	cluster = dir->DIR_FstClus;

	while (!FAT_cluster_isEOC(cluster)) {
		sector = FAT_FSoC(vol, cluster);
		if (diskReadC(vol, sector, vol->buffer))
			return (EIO);

		while (entry < (struct FAT *)vol->buffer + limit) {
			if (entry->DIR_Name[0] != DIR_ENTRY_FREE) {
				if (entry->DIR_Name[0] == DIR_ENTRY_LAST_FREE) {
					return (EOK);
				} else {
					return (EEXIST);
				}
			}
			++entry;
		}

		entry = (struct FAT *)vol->buffer;
		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	return (EOK);
}

/*
 * Flush the FAT to disk
 */
static int FAT_write_FAT_table(struct FATVolume *vol)
{
	unsigned i, sec = vol->PB.ResvdSecCnt;

	for (i = 0; i < vol->PB.NumFATs; i++) {
		if (diskWrite(vol, sec, vol->PB.FATSz16, (char *)vol->FAT))
			return (EIO);
		sec += vol->PB.FATSz16;
	}

	return (EOK);
}

/*
 * Clean a cluster chain previously allocated to a directory or a file.
 */
static int FAT_clear_cluster_chain(struct FATVolume *vol, struct FAT *entry)
{
	uint16_t cluster;
	uint16_t N = entry->DIR_FstClus;

	if (FAT_cluster_isFREE(N) || (!entry->DIR_FileSize && !(entry->DIR_Attr & ATTR_DIRECTORY)))
		return (EOK);

	while (!FAT_cluster_isEOC(N)) {
		cluster = FAT_get_cluster_from_table(vol, N);

		if (FAT_set_cluster_into_table(vol, N, (uint16_t) DIR_ENTRY_FREE))
			return (EINVAL);

		N = cluster;
	}

	return (EOK);
}

/*
 * Look for a free cluster and appends it to the cluster chain to which cluster belongs to.
 * cluster needs not to be the first cluster of a chain.
 * If a free cluster is found it is appended at the end of the chain and returned in newcluster.
 * Return 0 on success, -1 on failure
 */
static int FAT_append_cluster_chain(struct FATVolume *vol, uint16_t cluster, uint16_t *newcluster)
{
	uint16_t FATContent;
	uint16_t freecluster = FAT_get_free_cluster_from_table(vol);

	if (!freecluster) {
		return (ENOSPC);
	}

	if (cluster) {
		FATContent = FAT_get_cluster_from_table(vol, cluster);
		while (!FAT_cluster_isEOC(FATContent)) {
			cluster = FATContent;
			FATContent = FAT_get_cluster_from_table(vol, cluster);
		}

		if (FAT_set_cluster_into_table(vol, cluster, freecluster)) {
			return (EINVAL);
		}
	}

	if (FAT_set_EOC_into_table(vol, freecluster)) {
		/*
		 * TODO handle failure, in this case the FAT is corrupted and the
		 * cluster chain points somewhere but not where it should.
		 */
		FAT_set_EOC_into_table(vol, cluster);
		return (EINVAL);
	}

	*newcluster = freecluster;
	return (EOK);
}

/**************************************************************************************************
 **************************************************************************************************
 **************************             PUBLIC API             ************************************
 **************************************************************************************************
 **************************************************************************************************/

int FAT_mount(void *ctx, uint32_t first_sec_on_disk, struct FATVolume *vol)
{
	char *buffer = 0;
	struct ParameterBlock *bpb = 0;
	struct disk_geometry geom;

	if (!ctx || !vol)
		return (EINVAL);

	if (vol->flags & FLAG_MOUNTED) {
		return (EPERM);
	}

	vol->ctx = ctx;
	vol->FirstSector = first_sec_on_disk;

	if (disk_get_geometry(ctx, &geom))
		return (EINVAL);

	buffer = malloc(geom.bytes_per_sector);
	if (!buffer)
		return (ENOMEM);

	if (diskRead(vol, 0, first_sec_on_disk, buffer)) {
		free(buffer);
		return (EIO);
	}

	memcpy(&vol->PB, buffer, sizeof(vol->PB));
	free(buffer);

	bpb = &vol->PB;
	if (strncmp(bpb->FilSysType, "FAT16.1 ", sizeof(bpb->FilSysType)))
		return (EINVAL);

	vol->FirstDataSector = bpb->ResvdSecCnt + (bpb->NumFATs * bpb->FATSz16);
	vol->DataSectors = bpb->TotSec - (bpb->ResvdSecCnt + (bpb->NumFATs * bpb->FATSz16));
	vol->CountOfClusters = (uint16_t) (vol->DataSectors / bpb->SecPerClus);
	vol->FATSize = (uint16_t) (vol->CountOfClusters + 2);
	vol->FATEntriesPerSec = vol->PB.BytsPerSec / sizeof(struct FAT);
	vol->BytesPerCluster = vol->PB.BytsPerSec * vol->PB.SecPerClus;
	vol->FAT = malloc(bpb->FATSz16 * bpb->BytsPerSec);
	if (!vol->FAT) {
		memset(bpb, 0, sizeof(*bpb));
		vol->DataSectors = vol->FirstDataSector = 0;
		vol->CountOfClusters = 0;
		vol->FATSize = 0;
		vol->FATEntriesPerSec = 0;
		return (ENOMEM);
	}

	vol->buffer = malloc(vol->BytesPerCluster);
	if (!vol->buffer) {
		memset(bpb, 0, sizeof(*bpb));
		free(vol->FAT);
		vol->FAT = NULL;
		vol->DataSectors = vol->FirstDataSector = 0;
		vol->CountOfClusters = 0;
		vol->FATSize = 0;
		vol->FATEntriesPerSec = 0;
		return (ENOMEM);
	}

	if (diskRead(vol, bpb->ResvdSecCnt, bpb->FATSz16, (char *)vol->FAT)) {
		memset(bpb, 0, sizeof(*bpb));
		free(vol->FAT);
		free(vol->buffer);
		vol->FAT = NULL;
		vol->buffer = NULL;
		vol->FAT = 0;
		vol->DataSectors = vol->FirstDataSector = 0;
		vol->CountOfClusters = 0;
		vol->FATSize = 0;
		vol->FATEntriesPerSec = 0;
		return (EIO);
	}

	vol->flags |= FLAG_MOUNTED;
	vol->lastFreeFATEntry = 2;

	return (EOK);
}

int FAT_unmount(struct FATVolume *vol)
{
	if (!vol)
		return (EINVAL);

	if (vol->flags & FLAG_ACTIVE)
		return (EPERM);

	if (!(vol->flags & FLAG_MOUNTED))
		return (EPERM);

	/* flush FATs */
	FAT_write_FAT_table(vol);
	free(vol->FAT);
	free(vol->buffer);
	vol->FAT = NULL;
	vol->buffer = NULL;
	vol->ctx = 0;
	vol->flags &= ~FLAG_MOUNTED;

	return (EOK);
}

int FAT_get_entry(struct FATVolume *vol, const char *entryname, struct FAT *entry)
{
	struct FAT_direntry_search_result search;

	if (!vol || !entryname || !entry || !strlen(entryname))
		return (EINVAL);

	if (FAT_search_DIR_entry(vol, entryname, &search)) {
		memset(entry, 0, sizeof(*entry));
		return (EIO);
	}

	if (FAT_check_DIR_entry(&search.entry) > 0) {
		*entry = search.entry;
		return (EOK);
	}

	memset(entry, 0, sizeof(*entry));
	return (ENOTFOUND);
}

int FAT_create_entry(struct FATVolume *vol, const char *entryname, uint8_t attributes)
{
	size_t pos;
	size_t len;
	char localname[DIR_NAMELEN];
	uint16_t cluster, FATcluster;
	struct FAT_direntry_search_result containerfound, entryfound;
	char *name = 0;
	struct FAT *buffer = 0;
	struct FAT *dirbuffer = 0;
	int retcode = EOK;

	/* Check parameters */
	if (!vol || !entryname)
		return (EINVAL);

	len = strlen(entryname);
	if ((len < 2) || (entryname[0] != '\\'))
		return (EINVAL);
	if (len > PATH_MAX)
		return (ENAMETOOLONG);

	/* Check attributes, links cannot be create within this function */
	if (FAT_check_attrib(attributes))
		return (EINVAL);

	if (attributes & ATTR_LINK)
		return (EFTYPE);

	/* Find the last folder separator */
	pos = FAT_parse_directory_last(entryname, len);
	if ((len - pos - 1) > sizeof(entryfound.entry.DIR_Name)) {
		retcode = ENAMETOOLONG;
		goto terminate;
	}

	/* Copy the containing folder's name */
	name = malloc(pos + 1);
	if (!name) {
		retcode = ENOMEM;
		goto terminate;
	}

	strncpy(name, entryname, pos);
	name[pos] = 0;

	if (pos) {
		/* Look for the container */
		if (FAT_search_DIR_entry(vol, name, &containerfound)) {
			retcode = ENOENT;
			goto terminate;
		}
	}

	/* Build the desired entry name */
	if (FAT_build_DIR_name(entryname + pos + 1, len - pos - 1, localname)) {
		retcode = ESYNTAX;
		goto terminate;
	}

	cluster = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;

	while (!FAT_cluster_isEOC(cluster)) {
		if (EOK == FAT_dir_foreach(vol, localname, cluster, &entryfound, FAT_search_loop)) {
			retcode = EEXIST;
			goto terminate;
		}

		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	/*
	 * Names are valid, parent path exists, the new name is unique.
	 * Search for an empty directory entry.
	 */
	cluster = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;

	while (!FAT_cluster_isEOC(cluster)) {
		if (EOK == FAT_dir_foreach(vol, 0, cluster, &entryfound, FAT_search_free_loop))
			break;

		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	/*
	 * If we did not find an empty entry in a directory different than the root directory,
	 * and we hit the End Of File marker, we need more space so we need to allocate
	 * a new cluster for this directory.
	 */
	if (FAT_cluster_isEOC(cluster)) {
		FATcluster = FAT_get_free_cluster_from_table(vol);
		if (!FATcluster) {
			retcode = ENOSPC;
			goto terminate;
		}

		if (FAT_set_cluster_into_table(vol, cluster, FATcluster)) {
			retcode = EINVAL;
			goto terminate;
		}

		if (FAT_set_EOC_into_table(vol, FATcluster)) {
			/*
			 * TODO handle failure, in this case the FAT is corrupted and the
			 * cluster chain points somewhere but not where it should.
			 */
			FAT_set_EOC_into_table(vol, cluster);
			retcode = EINVAL;
			goto terminate;
		}

		if (FAT_write_FAT_table(vol)) {
			retcode = EIO;
			goto terminate;
		}

		entryfound.sector = FAT_FSoC(vol, cluster);
		entryfound.offset = 0;
		entryfound.container = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;
		if (FAT_write_FAT_table(vol)) {
			retcode = EIO;
			goto terminate;
		}
	}

	/* Clear entry */
	memset(&entryfound.entry, 0, sizeof(entryfound.entry));
	memcpy(entryfound.entry.DIR_Name, localname, sizeof(entryfound.entry.DIR_Name));
	entryfound.entry.DIR_Attr = attributes;
	entryfound.entry.DIR_FstClus = 0;

	FAT_update_timestamps(&entryfound.entry, FAT_TS_CREATE);

	/* Directories need a special treatment */
	if (attributes & ATTR_DIRECTORY) {
		FATcluster = FAT_get_free_cluster_from_table(vol);
		if (!FATcluster) {
			retcode = ENOSPC;
			goto terminate;
		}

		entryfound.entry.DIR_FstClus = FATcluster;

		/*
		 * We might not be in the root directory, we need to create the special entries
		 * "." and ".."
		 */
		dirbuffer = malloc(vol->BytesPerCluster);
		if (!dirbuffer) {
			retcode = ENOMEM;
			goto terminate;
		}

		memset(dirbuffer, 0, vol->BytesPerCluster);
		dirbuffer[0] = entryfound.entry;
		memset(dirbuffer[0].DIR_Name, ' ', sizeof(dirbuffer[0].DIR_Name));
		dirbuffer[0].DIR_Name[0] = '.';
		dirbuffer[0].DIR_FstClus = entryfound.entry.DIR_FstClus;
		dirbuffer[1] = dirbuffer[0];
		dirbuffer[1].DIR_Name[1] = '.';
		dirbuffer[1].DIR_FstClus = entryfound.container;

		if (diskWriteC(vol, FAT_FSoC(vol, FATcluster), (char *)dirbuffer)) {
			retcode = EIO;
			goto terminate;
		}

		free(dirbuffer);
		dirbuffer = 0;

		if (FAT_set_EOC_into_table(vol, FATcluster)) {
			retcode = EINVAL;
			goto terminate;
		}

		if (FAT_write_FAT_table(vol)) {
			retcode = EIO;
			goto terminate;
		}
	}

	/* Finally update the free entry and write it to disk */
	if (diskRead(vol, entryfound.sector, 1, vol->buffer)) {
		retcode = EIO;
		goto terminate;
	}

	buffer = (struct FAT *)vol->buffer;
	buffer[entryfound.offset] = entryfound.entry;
	if (diskWrite(vol, entryfound.sector, 1, vol->buffer)) {
		retcode = EIO;
		goto terminate;
	}

	free(name);
	return (EOK);

 terminate:
	if (name)
		free(name);
	if (dirbuffer)
		free(dirbuffer);
	return retcode;
}

int FAT_create_link(struct FATVolume *vol, const char *linkname, const char *entryname)
{
	size_t pos;
	size_t entrylen, linklen;
	char localname[DIR_NAMELEN];
	uint16_t cluster, FATcluster;
	struct FAT_direntry_search_result containerfound, entryfound;
	char *name = 0;
	struct FAT *buffer = 0;
	char *dirbuffer = 0;
	int retcode = EOK;

	/* Check parameters */
	if (!vol || !linkname || !entryname)
		return (EINVAL);

	linklen = strlen(linkname);
	if ((linklen < 2) || (linkname[0] != '\\'))
		return (EINVAL);

	if (linklen > PATH_MAX)
		return (ENAMETOOLONG);

	entrylen = strlen(entryname);
	if ((entrylen < 2) || (entryname[0] != '\\'))
		return (EINVAL);

	if (entrylen > PATH_MAX)
		return (ENAMETOOLONG);

	/* Find the last folder separator */
	pos = FAT_parse_directory_last(linkname, linklen);
	if ((linklen - pos - 1) > sizeof(entryfound.entry.DIR_Name)) {
		retcode = ENAMETOOLONG;
		goto terminate;
	}

	/* Copy the containing folder's name */
	name = malloc(pos + 1);
	if (!name) {
		retcode = ENOMEM;
		goto terminate;
	}

	strncpy(name, linkname, pos);
	name[pos] = 0;

	if (pos) {
		/* Look for the container */
		if (FAT_search_DIR_entry(vol, name, &containerfound)) {
			retcode = ENOENT;
			goto terminate;
		}
	}

	/* Build the desired entry name */
	if (FAT_build_DIR_name(linkname + pos + 1, linklen - pos - 1, localname)) {
		retcode = ESYNTAX;
		goto terminate;
	}

	cluster = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;

	while (!FAT_cluster_isEOC(cluster)) {
		if (EOK == FAT_dir_foreach(vol, localname, cluster, &entryfound, FAT_search_loop)) {
			retcode = EEXIST;
			goto terminate;
		}

		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	/*
	 * Names are valid, parent path exists, the new name is unique.
	 * Search for an empty directory entry.
	 */
	cluster = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;

	while (!FAT_cluster_isEOC(cluster)) {
		if (EOK == FAT_dir_foreach(vol, 0, cluster, &entryfound, FAT_search_free_loop))
			break;

		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	/*
	 * If we did not find an empty entry in a directory different than the root directory,
	 * and we hit the End Of File marker, we need more space so we need to allocate
	 * a new cluster for this directory.
	 */
	if (FAT_cluster_isEOC(cluster)) {
		FATcluster = FAT_get_free_cluster_from_table(vol);
		if (!FATcluster) {
			retcode = ENOSPC;
			goto terminate;
		}

		if (FAT_set_cluster_into_table(vol, cluster, FATcluster)) {
			retcode = EINVAL;
			goto terminate;
		}

		if (FAT_set_EOC_into_table(vol, FATcluster)) {
			/*
			 * TODO handle failure, in this case the FAT is corrupted and the
			 * cluster chain points somewhere but not where it should.
			 */
			FAT_set_EOC_into_table(vol, cluster);
			retcode = EINVAL;
			goto terminate;
		}

		if (FAT_write_FAT_table(vol)) {
			retcode = EIO;
			goto terminate;
		}

		entryfound.sector = FAT_FSoC(vol, cluster);
		entryfound.offset = 0;
		entryfound.container = (pos) ? containerfound.entry.DIR_FstClus : vol->PB.RootClus;
		if (FAT_write_FAT_table(vol)) {
			retcode = EIO;
			goto terminate;
		}
	}

	/* Clear entry */
	memset(&entryfound.entry, 0, sizeof(entryfound.entry));
	memcpy(entryfound.entry.DIR_Name, localname, sizeof(entryfound.entry.DIR_Name));
	entryfound.entry.DIR_Attr = ATTR_LINK;
	entryfound.entry.DIR_FileSize = (uint32_t) entrylen;

	FAT_update_timestamps(&entryfound.entry, FAT_TS_CREATE);

	/* Links need to store the file they points at */
	FATcluster = FAT_get_free_cluster_from_table(vol);
	if (!FATcluster) {
		retcode = ENOSPC;
		goto terminate;
	}

	entryfound.entry.DIR_FstClus = FATcluster;

	dirbuffer = malloc(vol->BytesPerCluster);
	if (!dirbuffer) {
		retcode = ENOMEM;
		goto terminate;
	}

	memset(dirbuffer, 0, vol->BytesPerCluster);
	strncpy(dirbuffer, entryname, entrylen);

	if (diskWriteC(vol, FAT_FSoC(vol, FATcluster), dirbuffer)) {
		retcode = EIO;
		goto terminate;
	}

	free(dirbuffer);
	dirbuffer = 0;
	if (FAT_set_EOC_into_table(vol, FATcluster)) {
		retcode = EINVAL;
		goto terminate;
	}

	if (FAT_write_FAT_table(vol)) {
		retcode = EIO;
		goto terminate;
	}

	/* Finally update the free entry and write it to disk */
	if (diskRead(vol, entryfound.sector, 1, vol->buffer)) {
		retcode = EIO;
		goto terminate;
	}

	buffer = (struct FAT *)vol->buffer;
	buffer[entryfound.offset] = entryfound.entry;
	if (diskWrite(vol, entryfound.sector, 1, vol->buffer)) {
		retcode = EIO;
		goto terminate;
	}

	free(name);
	return (EOK);

 terminate:
	if (name)
		free(name);
	if (dirbuffer)
		free(dirbuffer);
	return (retcode);
}

int FAT_modify_entry_attr(struct FATVolume *vol, const char *entryname, uint8_t attributes)
{
	struct FAT_direntry_search_result result;
	const uint8_t allowed = (ATTR_READ_ONLY | ATTR_HIDDEN | ATTR_SYSTEM);

	if (!vol || !entryname)
		return (EINVAL);

	/*
	 * Only a sub set of flags can be set, namely READ_ONLY, HIDDEN, SYSTEM.
	 * Other flags cannot be edited directly.
	 */
	if (attributes & ~allowed)
		return (EPERM);

	if (FAT_search_DIR_entry(vol, entryname, &result))
		return (ENOTFOUND);

	if (result.entry.DIR_Attr & (ATTR_LINK | ATTR_VOLUME_ID))
		return (EPERM);

	/* clear and set attributes */
	result.entry.DIR_Attr &= ~allowed;
	result.entry.DIR_Attr |= attributes;

	return FAT_write_DIR_entry(vol, &result);
}

int FAT_rename_entry(struct FATVolume *vol, const char *entryname, const char *newname)
{
	struct FAT_direntry_search_result entry, renentry;
	char localname[DIR_NAMELEN];
	uint16_t cluster;
	const uint8_t NOT_ALLOWED = (ATTR_SYSTEM | ATTR_VOLUME_ID);

	if (!vol || !entryname || !newname)
		return (EINVAL);

	if (FAT_search_DIR_entry(vol, entryname, &entry))
		return (ENOTFOUND);

	if (entry.entry.DIR_Attr & NOT_ALLOWED)
		return (EPERM);

	/* Build the desired new entry name */
	if (FAT_build_DIR_name(newname, strlen(newname), localname))
		return (ESYNTAX);

	/* if container is not null the entry is not in the root directory */
	cluster = entry.container;

	while (!FAT_cluster_isEOC(cluster)) {
		if (EOK == FAT_dir_foreach(vol, localname, cluster, &renentry, FAT_search_loop))
			return (EEXIST);

		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	memcpy(entry.entry.DIR_Name, localname, sizeof(entry.entry.DIR_Name));

	return FAT_write_DIR_entry(vol, &entry);
}

int FAT_truncate_entry(struct FATVolume *vol, const char *entryname)
{
	struct FAT_direntry_search_result entry;
	const uint8_t NOT_ALLOWED =
	    (ATTR_READ_ONLY | ATTR_SYSTEM | ATTR_DIRECTORY | ATTR_VOLUME_ID);

	if (!vol || !entryname)
		return (EINVAL);

	if (FAT_search_DIR_entry(vol, entryname, &entry))
		return (ENOTFOUND);

	if (entry.entry.DIR_Attr & NOT_ALLOWED)
		return (EPERM);

	if (FAT_clear_cluster_chain(vol, &entry.entry))
		return (EINVAL);

	entry.entry.DIR_FstClus = DIR_ENTRY_LAST_FREE;
	entry.entry.DIR_FileSize = 0;

	if (FAT_write_DIR_entry(vol, &entry))
		return (EIO);

	if (FAT_write_FAT_table(vol))
		return (EIO);

	return (EOK);
}

int FAT_delete_entry(struct FATVolume *vol, const char *entryname)
{
	struct FAT_direntry_search_result entry;
	const uint8_t NOT_ALLOWED = (ATTR_READ_ONLY | ATTR_SYSTEM | ATTR_VOLUME_ID);

	if (!vol || !entryname)
		return (EINVAL);

	if (FAT_search_DIR_entry(vol, entryname, &entry))
		return (ENOTFOUND);

	if (entry.entry.DIR_Attr & NOT_ALLOWED)
		return (EPERM);

	if (entry.entry.DIR_Attr & ATTR_DIRECTORY) {
		if (FAT_directory_is_void(vol, &entry.entry))
			return (EPERM);
	}

	entry.entry.DIR_Name[0] = DIR_ENTRY_FREE;

	if (FAT_write_DIR_entry(vol, &entry))
		return (EIO);

	if (FAT_clear_cluster_chain(vol, &entry.entry))
		return (EINVAL);

	if (FAT_write_FAT_table(vol))
		return (EIO);

	return (EOK);
}

static void FAT_print_statistics(struct FAT_statistics *stats)
{
	printf("\nFiles ......... : %u"
	       "\nDirectories ... : %u"
	       "\nLinks ......... : %u"
	       "\nAvailable ..... : %u"
	       "\nBytes total ... : %u"
	       "\n",
	       stats->totfiles, stats->totdirs, stats->totlinks, stats->totavail, stats->totbytes);
}

int FAT_list(struct FATVolume *vol, const char *directory)
{
	struct FAT_direntry_search_result search;
	uint16_t cluster;
	struct FAT_statistics stats = { 0, 0, 0, 0, 0 };

	if (!vol || !directory)
		return (EINVAL);

	if ((directory[0] == '\\') && (directory[1] == '\0')) {
		/* Search the root directory */
		FAT_list_cluster(vol, vol->PB.RootClus, &stats);
		FAT_print_statistics(&stats);
		return (EOK);
	}

	if (FAT_search_DIR_entry(vol, directory, &search)) {
		return (ENOENT);
	}

	if ((search.entry.DIR_Attr & ATTR_DIRECTORY) == 0) {
		FAT_print_entry(&search.entry);
		printf("\t\t1 Files\n");
		printf("\t\t0 Directory\n");
		return (EOK);
	}

	cluster = search.entry.DIR_FstClus;

	while (!FAT_cluster_isEOC(cluster)) {
		FAT_list_cluster(vol, cluster, &stats);
		cluster = FAT_get_cluster_from_table(vol, cluster);
	}

	FAT_print_statistics(&stats);
	return (EOK);
}

int FAT_read(struct FATVolume *vol,
	     const char *entryname,
	     unsigned offset, char *buffer, unsigned buflen, unsigned *readlen)
{
	struct FAT_direntry_search_result search;
	uint32_t sector;
	uint16_t cluster = 0;

	if (!vol || !entryname || !buffer || !buflen || !readlen)
		return (EINVAL);

	*readlen = 0;
	if (FAT_search_DIR_entry(vol, entryname, &search)) {
		return (ENOENT);
	}

	if (search.entry.DIR_Attr & (ATTR_DIRECTORY | ATTR_VOLUME_ID)) {
		return (EISDIR);
	}

	if (search.entry.DIR_FileSize <= offset) {
		return (EOF);
	}

	/* Trim buffer size */
	if (search.entry.DIR_FileSize - offset < buflen)
		buflen = search.entry.DIR_FileSize - offset;

	/*
	 *
	 *                          File
	 *      +----------+----------+----------+---------+
	 *      |          |          |          |         |
	 * .... |  cluster |  cluster |  cluster |  cluster| ....
	 *      |          |          |          |         |
	 *      +----------+----------+----------+---------+
	 *           ^                             ^
	 *           |                             |
	 *        offset ---------------------- buflen
	 *
	 * Given a random offset the buffer to be copied can span clusters
	 * and may require partial copies if the offset is not aligned to the cluster size or
	 * the buffer length as well.
	 */

	cluster = FAT_lookup_FAT_table(vol, &search.entry, offset);
	if (!FAT_cluster_isReadable(cluster)) {
		return (EIO);
	}
	sector = FAT_FSoC(vol, cluster);

	FAT_update_timestamps(&search.entry, FAT_TS_READ);

	if (FAT_write_DIR_entry(vol, &search)) {
		return (EIO);
	}

	if (offset % vol->BytesPerCluster) {
		if (diskReadC(vol, sector, vol->buffer))
			return (EIO);

		/* prune the offset to be relative to the starting sector */
		offset %= vol->BytesPerCluster;
		memcpy(buffer, vol->buffer + offset, MIN(buflen, vol->BytesPerCluster - offset));
		*readlen += MIN(buflen, vol->BytesPerCluster - offset);
		buflen -= MIN(buflen, vol->BytesPerCluster - offset);
		if (!buflen)
			return (EOK);

		buffer += MIN(buflen, vol->BytesPerCluster - offset);
		cluster = FAT_get_cluster_from_table(vol, cluster);
		sector = FAT_FSoC(vol, cluster);
	}

	while (buflen >= vol->BytesPerCluster) {
		if (!FAT_cluster_isReadable(cluster)) {
			/* EIO or EOK */
			if (FAT_cluster_isEOC(cluster))
				return (EOK);

			return (EIO);
		}

		if (diskReadC(vol, sector, vol->buffer))
			return (EIO);

		memcpy(buffer, vol->buffer, vol->BytesPerCluster);
		*readlen += vol->BytesPerCluster;
		buffer += vol->BytesPerCluster;
		buflen -= vol->BytesPerCluster;
		cluster = FAT_get_cluster_from_table(vol, cluster);
		sector = FAT_FSoC(vol, cluster);
	}

	if (buflen) {

		/*
		 * We are left with a final read of one cluster
		 */
		if (!FAT_cluster_isReadable(cluster)) {
			if (FAT_cluster_isEOC(cluster))
				return (EOK);

			return (EIO);
		}

		if (diskReadC(vol, sector, vol->buffer))
			return (EIO);

		memcpy(buffer, vol->buffer, buflen);
		*readlen += buflen;
	}

	return (EOK);
}

/*
 * static functions in use by FAT_write()
 */
static void
FAT_write_update_on_disk(int appended,
			 uint32_t filepos,
			 struct FATVolume *vol, struct FAT_direntry_search_result *direntry)
{
	if (filepos > direntry->entry.DIR_FileSize)
		direntry->entry.DIR_FileSize = filepos;
	if (appended)
		FAT_write_FAT_table(vol);
	FAT_update_timestamps(&direntry->entry, FAT_TS_WRITE);
	FAT_write_DIR_entry(vol, direntry);
}

static int
FAT_write_get_first(unsigned filepos,
		    struct FATVolume *vol, struct FAT *entry, uint16_t *newcluster)
{
	uint16_t cluster = FAT_lookup_FAT_table(vol, entry, filepos);
	int retval;

	/*
	 * clusters 0 and 1 are reserved; cluster 0 is stored in FAT entries for void files.
	 * EOC means the offset requires a new free cluster to be appended.
	 */
	if (FAT_cluster_isFREE(cluster)) {
		retval = FAT_append_cluster_chain(vol, 0, newcluster);
		return (retval) ? retval : 1;
	}
	if (FAT_cluster_isEOC(cluster)) {
		retval = FAT_append_cluster_chain(vol, entry->DIR_FstClus, newcluster);
		return (retval) ? retval : 1;
	}
	if (FAT_cluster_isBAD(cluster)) {
		return (EINVAL);
	}

	*newcluster = cluster;
	return (EOK);
}

static int FAT_write_get_next(uint16_t cluster, struct FATVolume *vol, uint16_t *newcluster)
{
	uint16_t FATContent = FAT_get_cluster_from_table(vol, cluster);

	/* This is the last cluster in the chain */
	if (FAT_cluster_isEOC(FATContent)) {
		return (FAT_append_cluster_chain(vol, cluster, newcluster));
	} else if (FAT_cluster_isBAD(FATContent) || FAT_cluster_isFREE(FATContent)) {
		return -1;
	}

	*newcluster = FATContent;
	return 0;
}

int FAT_write(struct FATVolume *vol,
	      const char *entryname,
	      unsigned offset, char *buffer, unsigned buflen, unsigned *writelen)
{
	struct FAT_direntry_search_result search;
	uint32_t sector;
	uint16_t cluster = 0;
	unsigned origbuflen = buflen;
	int appended = 0;
	uint32_t filepos;

	if (!vol || !entryname || !buffer || !buflen || !writelen)
		return (EINVAL);

	*writelen = 0;

	if (FAT_search_DIR_entry(vol, entryname, &search)) {
		return (ENOENT);
	}

	if (search.entry.DIR_Attr & (ATTR_DIRECTORY | ATTR_READ_ONLY | ATTR_LINK | ATTR_VOLUME_ID)) {
		return (EISDIR);
	}

	/*
	 * The check is slightly different here than in FAT_read, the reason is, it is not possible
	 * to read PAST the last byte, but it MUST BE POSSIBLE to write PAST the last byte (off by one!)
	 * to append data.
	 */
	if (search.entry.DIR_FileSize < offset) {
		return (EOF);
	}
	filepos = offset;

	/*
	 *
	 *                          File
	 *      +----------+----------+----------+---------+
	 *      |          |          |          |         |
	 * .... |  cluster |  cluster |  cluster |  cluster| ....
	 *      |          |          |          |         |
	 *      +----------+----------+----------+---------+
	 *           ^                             ^
	 *           |                             |
	 *        offset ---------------------- buflen
	 *
	 * Given a random offset the buffer to be written can span clusters
	 * and may require partial copies if the offset is not aligned to the cluster size or
	 * the buffer length as well.
	 */

	appended = FAT_write_get_first(filepos, vol, &search.entry, &cluster);
	if (appended < 0) {
		return (appended);
	} else if ((appended > 0) && (filepos < vol->BytesPerCluster)) {
		search.entry.DIR_FstClus = cluster;
	}

	sector = FAT_FSoC(vol, cluster);

	if (offset % vol->BytesPerCluster) {
		if (diskReadC(vol, sector, vol->buffer)) {
			return (EIO);
		}

		/* prune the offset to be relative to the starting sector */
		offset %= vol->BytesPerCluster;
		memcpy(vol->buffer + offset, buffer, MIN(buflen, vol->BytesPerCluster - offset));
		if (diskWriteC(vol, sector, vol->buffer)) {
			return (EIO);
		}
		buffer += MIN(buflen, vol->BytesPerCluster - offset);
		filepos += MIN(buflen, vol->BytesPerCluster - offset);
		buflen -= MIN(buflen, vol->BytesPerCluster - offset);
		*writelen = origbuflen - buflen;
		if (!buflen) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EOK);
		}
		appended = FAT_write_get_next(cluster, vol, &cluster);
		if (appended < 0) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EIO);
		}
		sector = FAT_FSoC(vol, cluster);
	}

	while (buflen >= vol->BytesPerCluster) {
		memcpy(vol->buffer, buffer, vol->BytesPerCluster);
		if (diskWriteC(vol, sector, buffer)) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EIO);
		}

		filepos += vol->BytesPerCluster;
		buffer += vol->BytesPerCluster;
		buflen -= vol->BytesPerCluster;
		*writelen = origbuflen - buflen;
		if (!buflen) {
			break;
		}

		appended = FAT_write_get_next(cluster, vol, &cluster);
		if (appended < 0) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EIO);
		}
		sector = FAT_FSoC(vol, cluster);
	}

	if (buflen) {
		/*
		 * We are left with a final write of one cluster
		 */
		if (diskReadC(vol, sector, vol->buffer)) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EIO);
		}
		memcpy(vol->buffer, buffer, buflen);
		if (appended)
			memset(vol->buffer + buflen, 0, vol->BytesPerCluster - buflen);
		if (diskWriteC(vol, sector, vol->buffer)) {
			FAT_write_update_on_disk(appended, filepos, vol, &search);
			return (EIO);
		}
		filepos += buflen;
	}

	*writelen = origbuflen;
	FAT_write_update_on_disk(appended, filepos, vol, &search);
	return (EOK);
}

int FAT_available(struct FATVolume *vol, uint32_t *bytes, uint16_t *clusters)
{
	unsigned i;
	uint16_t freeclusters = 0;

	if (!vol || !vol->FAT || !(bytes || clusters))
		return (EINVAL);

	for (i = 2; i < vol->FATSize; i++)
		if (FAT_cluster_isFREE(vol->FAT[i]))
			freeclusters++;

	if (clusters)
		*clusters = freeclusters;
	if (bytes)
		*bytes = freeclusters * vol->BytesPerCluster;

	return (EOK);
}
