/*
 * DiegOS Operating System source code
 *
 * Copyright (C) 2012 - 2026 Diego Gallizioli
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

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>
#include <unistd.h>
#include <fcntl.h>
#include <diegos/kernel.h>
#include <diegos/drivers_ioctl.h>
#include <fs/fs.h>
#include <fs/bpb_data.h>
#include <fs/mbr_data.h>
#include <fs/fs_dump.h>

#include "disk_access.h"
#include "fat.h"
#include "fs_private.h"

static LIST_STATIC_INIT(partitions_list);
static LIST_STATIC_INIT(volumes_list);

static int disk_name2cdp(const char *diskname, partition_cdp_t *cdp)
{
	size_t pos = 0;
	size_t len = strlen(diskname);

	while (diskname[pos] && (isalpha(diskname[pos])) && (pos < len)) {
		pos++;
	}

	if (pos == 0 || (pos == len)) {
		return (EINVAL);
	}

	if (!(pos < sizeof(cdp->controller) || !isdigit(diskname[pos]))) {
		return (ESYNTAX);
	}

	memset(cdp, 0, sizeof(*cdp));
	strncpy(cdp->controller, diskname, pos + 1);

	++pos;
	if (pos > len - 2) {
		return (ESYNTAX);
	}

	if (diskname[pos] != 'd') {
		return (ESYNTAX);
	}

	++pos;
	cdp->disk = 9 - ('9' - diskname[pos]);
	cdp->partition = 0;

	return (EOK);
}

int fs_search_for_partitions(const char *diskname)
{
	int retcode;
	partitions_t *partpriv;
	unsigned part_counter = 0, i;
	char buffer[DEF_BLOCK_SIZE];
	struct BPB *pbpb;
	struct MBR *pmbr;
	int fd;
	partition_cdp_t cdp;
	unsigned lba_sectors;

	if (!diskname) {
		return (EINVAL);
	}

	/*
	 * skip /dev/
	 */
	if (disk_name2cdp(diskname + 5, &cdp) != EOK) {
		printf("Bad partition name %s\n", diskname + 5);
		return (EINVAL);
	}

	fd = open(diskname, O_RDONLY, 0);
	if (fd < 0) {
		printf("failed opening %s : %s\n", diskname, strerror(errno));
		return (EIO);
	}

	retcode = read(fd, buffer, sizeof(buffer));
	if (retcode != sizeof(buffer)) {
		printf("failed reading %s : %s\n", diskname, strerror(errno));
		close(fd);
		return (EIO);
	}

	lba_sectors = cdp.disk;
	retcode = ioctl(fd, BLK_GET_LBA, &lba_sectors);
	if (retcode != EOK) {
		printf("failed getting sectors for %s : %s\n", diskname, strerror(errno));
		close(fd);
		return (EIO);
	}

	retcode = close(fd);
	if (retcode != EOK) {
		return (retcode);
	}

	/*
	 * Check if this is a boot sector or not
	 */
	if ((buffer[510] != (char)0x55) || (buffer[511] != (char)0xAA)) {
		return (ENXIO);
	}

	/*
	 * Look for MBR or a boot floppy
	 */
	pbpb = (struct BPB *)buffer;
	if (strncmp(pbpb->BS_FilSysType, "FAT16.1 ", sizeof(pbpb->BS_FilSysType)) == 0) {

		/* Floppy disk image with FAT16.1 file system */
		partpriv = malloc(sizeof(*partpriv));
		if (!partpriv) {
			return (ENOMEM);
		}

		partpriv->dev = device_lookup_name(diskname + 5);
		partpriv->partition.disk_no = cdp.disk;
		partpriv->partition.partition_no = part_counter++;
		partpriv->partition.start_sector = 1;
		partpriv->partition.end_sector = lba_sectors - 1;
		if (partition_cdp2name(&cdp, partpriv->partition.name) != EOK) {
			free(partpriv);
			return (EINVAL);
		}

		if (EOK != list_append(&partitions_list, &partpriv->header)) {
			free(partpriv);
			return (EPERM);
		}

		print_BPB(pbpb);

		printf("Add %s\n", partpriv->partition.name);
	} else {
		/*
		 * parse MBR
		 */
		pmbr = (struct MBR *)buffer;
		for (i = 0; i < NELEMENTS(pmbr->partitions); i++) {

			partpriv = malloc(sizeof(*partpriv));
			if (!partpriv) {
				return (ENOMEM);
			}

			if (pmbr->partitions[i].type == PART_FAT16_1) {
				/* FAT16.1 partition */
				partpriv->dev = device_lookup_name(diskname + 5);
				partpriv->partition.disk_no = cdp.disk;
				partpriv->partition.partition_no = part_counter++;
				partpriv->partition.start_sector =
				    pmbr->partitions[i].LBA_first_sector;
				partpriv->partition.end_sector =
				    partpriv->partition.start_sector +
				    pmbr->partitions[i].num_of_sectors - 1;
				if (partition_cdp2name(&cdp, partpriv->partition.name) != EOK) {
					free(partpriv);
					return (EINVAL);
				}

				if (EOK != list_append(&partitions_list, &partpriv->header)) {
					free(partpriv);
					return (EPERM);
				}
				printf("Add %s", partpriv->partition.name);
				if (pmbr->partitions[i].status & 0x80) {
					printf(", ACTIVE\n");
				} else {
					putchar('\n');
				}
			} else if (pmbr->partitions[i].type == PART_AOPDS) {
				/* DiegOS boot partition */
				partpriv->dev = device_lookup_name(diskname + 5);
				partpriv->partition.disk_no = cdp.disk;
				partpriv->partition.partition_no = part_counter++;
				partpriv->partition.start_sector =
				    pmbr->partitions[i].LBA_first_sector;
				partpriv->partition.end_sector =
				    partpriv->partition.start_sector +
				    pmbr->partitions[i].num_of_sectors - 1;

				if (partition_cdp2name(&cdp, partpriv->partition.name) != EOK) {
					free(partpriv);
					return (EINVAL);
				}

				if (EOK != list_append(&partitions_list, &partpriv->header)) {
					free(partpriv);
					return (EPERM);
				}

				printf("Add %s, DiegOS boot partition", partpriv->partition.name);
				/* Error !!! */
				if ((pmbr->partitions[i].status & 0x80) == 0) {
					printf(", NOT ACTIVE?\n");
				} else {
					putchar('\n');
				}
			}
		}
	}

	return 0;
}

int fs_mount_partition(const char *partname, const char letter)
{
	partitions_t *part;
	volumes_t *vol;
	void *ctx = NULL;
	struct FATVolume *fatvol;

	if (!partname || !isalpha(letter))
		return (EINVAL);

	/*
	 * Start looking for the partition
	 */
	if (list_count(&partitions_list) == 0)
		return (ENOTFOUND);

	part = list_head(&partitions_list);
	while (part) {
		if (strncmp(part->partition.name, partname, sizeof(part->partition.name)) == 0)
			break;
		part = (partitions_t *) (part->header.next);
	}

	if (!part)
		return (ENOTFOUND);

	/*
	 * Check if the name 'letter' is already mounted,
	 * and check if the specified partition is already mounted
	 */
	vol = list_head(&volumes_list);
	while (vol) {
		if (vol->volume.mount_letter == toupper(letter)) {
			return (EBUSY);
		}
		if (strncmp
		    (vol->volume.partition->name, partname,
		     sizeof(vol->volume.partition->name)) == 0) {
			return (EBUSY);
		}
		vol = (volumes_t *) (vol->header.next);
	}

	/*
	 * Try mounting FAT16.1
	 */
	fatvol = calloc(1, sizeof(*fatvol));
	if (!fatvol)
		return (ENOMEM);

	vol = calloc(1, sizeof(*vol));
	if (!vol) {
		free(fatvol);
		return (ENOMEM);
	}

	if (disk_init(part->partition.name, &ctx) == EOK) {
		if (FAT_mount(ctx, part->partition.start_sector, fatvol) != EOK) {
			disk_done(ctx);
			free(fatvol);
			free(vol);
			return (EPERM);
		}
		/* Floppy disk image with FAT16.1 file system */
		vol->opaque = fatvol;
		vol->volume.partition = &part->partition;
		vol->volume.flags = VOLUME_IS_MOUNTED | VOLUME_IS_VALID;
		vol->volume.mount_letter = toupper(letter);
		vol->volume.opaque = ctx;

		if (EOK != list_append(&volumes_list, &vol->header)) {
			FAT_unmount(fatvol);
			disk_done(ctx);
			free(fatvol);
			free(vol);
			return (EPERM);
		}
		printf("Mount volume %c on %s file system is FAT16.1\n",
		       vol->volume.mount_letter, part->partition.name);
	}

	return (EOK);
}

int fs_unmount_partition(const char letter)
{
	volumes_t *vol;
	int retcode;

	if (!isalpha(letter))
		return (EINVAL);

	/*
	 * Check if the name 'letter' is mounted
	 */
	vol = list_head(&volumes_list);
	while (vol) {
		if (vol->volume.mount_letter == toupper(letter)) {
			break;
		}
		vol = (volumes_t *) (vol->header.next);
	}

	if (!vol)
		return (ENOTFOUND);

	retcode = FAT_unmount((struct FATVolume *)vol->opaque);
	if (retcode)
		return (retcode);

	disk_done(vol->volume.opaque);
	free(vol->opaque);
	free(vol);

	return (EOK);
}

int fs_mount_all_partitions()
{
	partitions_t *part;
	char letter = 'A';
	int retcode;

	if (list_count(&partitions_list) == 0)
		return (EOK);

	part = list_head(&partitions_list);
	while (part) {
		retcode = fs_mount_partition(part->partition.name, letter);
		if (retcode)
			return (retcode);
		part = (partitions_t *) (part->header.next);
		++letter;
	}

	return (EOK);
}

int fs_get_partition(const char *name, partition_t *part)
{
	partitions_t *cursor;

	if (!name || !part)
		return (EINVAL);

	if (list_count(&partitions_list) == 0)
		return (EEXIST);

	cursor = list_head(&partitions_list);
	while (cursor) {
		if (strncmp(cursor->partition.name, name, sizeof(cursor->partition.name)) == 0) {
			*part = cursor->partition;
			return (EOK);
		}
		cursor = (partitions_t *) (cursor->header.next);
	}

	return (EEXIST);
}

int fs_get_volume(const char letter, volume_t *vol)
{
	volumes_t *cursor;

	if (!vol)
		return (EINVAL);

	if (list_count(&volumes_list) == 0)
		return (ENXIO);

	cursor = list_head(&volumes_list);
	while (cursor) {
		if (cursor->volume.mount_letter == toupper(letter)) {
			*vol = cursor->volume;
			return (EOK);
		}
		cursor = (volumes_t *) (cursor->header.next);
	}

	return (ENOTFOUND);
}

static char *flags2str(int flags)
{
	static char buffer[41] = "is ";

	if (flags & VOLUME_IS_READONLY)
		strcat(buffer, "read-only, ");
	else
		strcat(buffer, "read-write, ");

	if (flags & VOLUME_IS_DIRTY)
		strcat(buffer, "dirty, ");
	else
		strcat(buffer, "clean, ");

	if (flags & VOLUME_IS_VALID)
		strcat(buffer, "valid, ");
	else
		strcat(buffer, "invalid, ");

	if (flags & VOLUME_IS_MOUNTED)
		strcat(buffer, "mounted ");
	else
		strcat(buffer, "not mounted ");

	if (!flags)
		strcat(buffer, "in an unknown state ");

	return buffer;
}

void dump_volumes_list()
{
	volumes_t *vol;

	printf("\n--- VOLUMES LIST ----------------------------------------------\n");
	if (list_count(&volumes_list)) {
		vol = list_head(&volumes_list);
		while (vol) {
			printf("\nVolume %c %s on partition %s",
			       vol->volume.mount_letter,
			       flags2str(vol->volume.flags), vol->volume.partition->name);
			vol = (volumes_t *) (vol->header.next);
		}
	}
	printf("\n-----------------------------------------------------------------\n");
}

void dump_partitions_list()
{
	partitions_t *part;

	printf("\n--- PARTITIONS LIST ---------------------------------------------\n");
	if (list_count(&partitions_list)) {
		part = list_head(&partitions_list);
		while (part) {
			printf("\nPartition %s on disk %u (%s)",
			       part->partition.name,
			       part->partition.disk_no, part->dev->header.name);
			part = (partitions_t *) (part->header.next);
		}
	}
	printf("\n-----------------------------------------------------------------\n");
}
