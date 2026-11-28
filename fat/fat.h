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

#ifndef FAT_H
#define FAT_H

#include "fat_data.h"

/**
 * @brief FAT_mount mounts a FAT file system. The storage media is accessed through disk_access
 * API calls. The opaque context ctx is provided from the disk_access API.
 * The first sector on disk instructs the FS mount code where to start reading data. On success
 * the FATVolume structure is filled with data.
 * It is a responsibility of the caller to get a context from the disk_access API before
 * mounting a FAT volume.
 *
 * PARAMETERS IN
 * @param ctx a context provided by disk_access to read from and write to the storage media
 * @param firstSecOnDisk the first sector on storage with FAT data
 * @param vol output structure filled with volume informations
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid or the filesystem signature is invalid
 * @return EPERM if the volume is already mounted
 * @return ENOMEM if memory cannot be allocated
 * @return EIO if disk geometry or FAT reads fail
 */
int FAT_mount(void *ctx, uint32_t first_sec_on_disk, struct FATVolume *vol);

/**
 * @brief FAT_unmount unmounts a FAT file system. Flags and data in vol are cleared accordingly.
 *
 * PARAMETERS IN
 * @param vol volume structure
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if vol is null
 * @return EPERM if the volume is active or is not mounted
 */
int FAT_unmount(struct FATVolume *vol);

/**
 * @brief FAT_get_entry looks for an entry in the file system and copy it to the caller
 * by filling entry.
 * entryname is a standard file name path, it can point to either a file or a directory.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param entry FAT entry return value
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return EIO if searching the directory entries fails
 * @return ENOTFOUND if no valid FAT entry is found
 */
int FAT_get_entry(struct FATVolume *vol, const char *entryname, struct FAT *entry);

/**
 * @brief FAT_create_entry creates a new entry in the file system, provided that it is not
 * already present.
 * The attributes parameter values are a responsibility of the caller, in other words, the caller
 * must know what he is doing with attributes.
 * ATTR_READ_ONLY, ATTR_HIDDEN and ATTR_SYSTEM can be attributes of files.
 * ATTR_VOLUME_ID identifies a special file used to store the volume name, it can exists only
 * in the root directory and cannot be combined with other flags.
 * ATTR_DIRECTORY identifies directories rather than files.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param file attributes ATTR_*
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters or attributes are invalid
 * @return EFTYPE if ATTR_LINK is used
 * @return ENAMETOOLONG if a path or entry name is too long
 * @return ENOMEM if memory cannot be allocated
 * @return ENOENT if the containing directory does not exist
 * @return ESYNTAX if the entry name contains invalid characters
 * @return EEXIST if the entry already exists
 * @return ENOSPC if no free cluster is available
 * @return EIO if disk reads or writes fail
 */
int FAT_create_entry(struct FATVolume *vol, const char *entryname, uint8_t attributes);

/**
 * @brief FAT_create_link creates a new entry in the file system, provided that it is not
 * already present.
 * The attribute is set to ATTR_LINK and the link is set to point to entryname.
 * linkname and entryname must be full path names.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param linkname standard path name string
 * @param entryname standard path name string
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return ENAMETOOLONG if a path or entry name is too long
 * @return ENOMEM if memory cannot be allocated
 * @return ENOENT if the containing directory does not exist
 * @return ESYNTAX if the link name contains invalid characters
 * @return EEXIST if the link already exists
 * @return ENOSPC if no free cluster is available
 * @return EIO if disk reads or writes fail
 */
int FAT_create_link(struct FATVolume *vol, const char *linkname, const char *entryname);

/**
 * @brief FAT_modify_entry_attr updates attributes of entryname with attributes.
 * The attributes parameter values are a responsibility of the caller, in other words, the caller
 * must know what he is doing with attributes.
 * Only the following attributes can be set:
 *
 * ATTR_READ_ONLY  0x01
 * ATTR_HIDDEN     0x02
 * ATTR_SYSTEM     0x04
 *
 * Links and volume ID are not editable.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param attributes ATTR_*
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return EPERM if attributes or the entry type is not editable
 * @return ENOTFOUND if the entry does not exist
 * @return EIO if the directory entry cannot be written
 */
int FAT_modify_entry_attr(struct FATVolume *vol, const char *entryname, uint8_t attributes);

/**
 * @brief FAT_rename_entry rename entryname with newname.
 * entryname must be a fully qualified path to a FAT entry.
 * newname must be a valid FAT name.
 * Attributes are not changed.
 * Timestamps are updated accordingly.
 * Any entry (except for the volume name) can be renamed.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param newname new name for this entry
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return ENOTFOUND if the entry does not exist
 * @return EPERM if the entry type cannot be renamed
 * @return ESYNTAX if the new name contains invalid characters
 * @return EEXIST if the new name already exists
 * @return EIO if the directory entry cannot be written
 */
int FAT_rename_entry(struct FATVolume *vol, const char *entryname, const char *newname);

/**
 * @brief FAT_truncate_entry truncates a file, i.e. set its size to 0 and releases the
 * clusters to the file system.
 * Can be applied only to files, not read-only and not hidden.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid or the cluster chain cannot be cleared
 * @return ENOTFOUND if the entry does not exist
 * @return EPERM if the entry type cannot be truncated
 * @return EIO if the directory entry or FAT table cannot be written
 */
int FAT_truncate_entry(struct FATVolume *vol, const char *entryname);

/**
 * @brief FAT_delete_entry deletes an FAT entry.
 * If the entry is a directory the same must be void to be deleted,
 * in other words all files in the directory must have been previously
 * deleted.
 * If the entry is read-only or hidden the entry cannot be deleted.
 * If the entry is a link the link will not be followed, i.e. the link itself will
 * be deleted but not the entry it points at.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid or the cluster chain cannot be cleared
 * @return ENOTFOUND if the entry does not exist
 * @return EPERM if the entry type cannot be deleted or a directory is not void
 * @return EIO if disk reads or writes fail
 */
int FAT_delete_entry(struct FATVolume *vol, const char *entryname);

/**
 * @brief FAT_read reads up to buflen bytes from the file entryname into buffer, starting at offset
 * bytes from the file beginning.
 * The return code gives the status of the operation, the number of bytes copied into buffer is
 * stored in readlen.
 * The number of bytes stored in buffer might be less than buflen and there are several reasons for
 * this: the file is shorter than buflen bytes, the remaining bytes from offset are less than
 * buflen, an error was encountered.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param offset offset in bytes from the beginning if the file
 * @param buffer pointer to a memory buffer
 * @param buflen size of the memory area pointed by buffer
 *
 * PARAMETERS OUT
 * @param readlen the actual number of bytes copied into buffer
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return ENOENT if the entry does not exist
 * @return EISDIR if the entry is a directory or volume identifier
 * @return EOF if offset is at or beyond the file size
 * @return EIO if disk reads or directory entry writes fail
 */
int FAT_read(struct FATVolume *vol,
	     const char *entryname,
	     unsigned offset, char *buffer, unsigned buflen, unsigned *readlen);

/**
 * @brief FAT_write writes up to buflen bytes from buffer to the file entryname, starting at offset
 * bytes from the file beginning.
 * The return code gives the status of the operation, the number of bytes copied into the file is
 * stored in writelen.
 * The number of bytes stored in the file might be less than buflen and there are several reasons for
 * this: the file is shorter than buflen bytes, the remaining bytes from offset are less than
 * buflen, an error was encountered.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param entryname standard path name string
 * @param offset offset in bytes from the beginning if the file
 * @param buffer pointer to a memory buffer
 * @param buflen size of the memory area pointed by buffer
 *
 * PARAMETERS OUT
 * @param writelen the actual number of bytes copied into the file
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid or a FAT cluster is invalid
 * @return ENOENT if the entry does not exist
 * @return EISDIR if the entry is a directory, read-only, link, or volume identifier
 * @return EOF if offset is beyond the file size
 * @return ENOSPC if no free cluster is available
 * @return EIO if disk reads or writes fail
 */
int FAT_write(struct FATVolume *vol,
	      const char *entryname,
	      unsigned offset, char *buffer, unsigned buflen, unsigned *writelen);

/**
 * @brief FAT_list prints in a nice textual fashion the contents of a directory.
 *
 * PARAMETERS IN
 * @param vol volume structure
 * @param directory standard path name string
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return ENOENT if the directory does not exist
 */
int FAT_list(struct FATVolume *vol, const char *directory);

/**
 * @brief FAT_available computes the remaining clusters and bytes in the user data area.
 *
 * PARAMETERS IN
 * @param vol volume structure
 *
 * PARAMETERS OUT
 * @param bytes returned available bytes
 * @param clusters returned available clusters
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 */
int FAT_available(struct FATVolume *vol, uint32_t * bytes, uint16_t * clusters);

#endif
