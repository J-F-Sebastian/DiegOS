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

#ifndef _FS_H_
#define _FS_H_

#include <fs/partition.h>
#include <fs/volume.h>
#include <diegos/devices.h>

/**
 * @brief fs_search_for_partitions reads the device MBR or boot sector and adds
 * supported FAT16.1 and DiegOS boot partitions to the internal partition list.
 *
 * PARAMETERS IN
 * @param diskname name of the disk (device) to search for partitions
 *
 * RETURNS
 * @return EOK on success
 * @return ENOMEM if memory for a partition cannot be allocated
 * @return EPERM if a partition cannot be appended to the partition list
 * @return EBUSY, ENOTBLK, EPERM, EAGAIN, ENOMEM, EACCES or EIO if the device
 *         I/O request fails
 */
int fs_search_for_partitions(const char *diskname);

/**
 * @brief fs_mount_all_partitions initializes disk contexts and mounts every
 * discovered FAT16.1 partition.
 *
 * PARAMETERS IN
 * None
 *
 * RETURNS
 * @return EOK on success or if no partitions are available
 * @return ENOMEM if memory for a volume cannot be allocated
 * @return EPERM if a volume cannot be appended to the volume list
 */
int fs_mount_all_partitions(void);

/*
 * @brief fs_mount_partition mounts a partition by its name and mount letter.
 *
 * PARAMETERS IN
 * @param partname partition name
 * @param letter mount letter
 *
 * RETURNS
 * @return EOK on success
 * @return ENOTFOUND if the partition does not exist
 * @return ENOMEM if it was not possible to alloc data
 * @return EBUSY if the volume letter is alrey in use
 * @return EINVAL if partname is null or letter is not a valid alphabet character
 * @return EPERM if mount operations failed
 */
int fs_mount_partition(const char *partname, const char letter);

/*
 * @brief fs_unmount_partition unmounts a partition by its mount letter.
 *
 * PARAMETERS IN
 * @param letter mount letter
 *
 * RETURNS
 * @return EOK on success
 * @return ENOTFOUND if the partition does not exist
 * @return EINVAL if letter is not a valid alphabet character
 */
int fs_unmount_partition(const char letter);

/**
 * @brief fs_get_partition looks up a partition by its name and copies it to part.
 *
 * PARAMETERS IN
 * @param name partition name
 *
 * PARAMETERS OUT
 * @param part partition structure receiving the matching partition
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if name or part is null
 * @return EEXIST if no partitions are available or the named partition does not exist
 */
int fs_get_partition(const char *name, partition_t * part);

/**
 * @brief fs_get_volume looks up a mounted volume by its mount letter and copies
 * it to vol.
 *
 * PARAMETERS IN
 * @param letter volume mount letter
 *
 * PARAMETERS OUT
 * @param vol volume structure receiving the matching mounted volume
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if vol is null
 * @return EEXIST if no volumes are available or the requested volume does not exist
 */
int fs_get_volume(const char letter, volume_t * vol);

#endif
