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

#ifndef _FS_PRIVATE_H_
#define _FS_PRIVATE_H_

#include <fs/partition.h>
#include <fs/volume.h>
#include <diegos/drivers.h>
#include <diegos/devices.h>
#include <libs/list.h>

/* FAT16.1 File System */
#define PART_FAT16_1 0x0D
/* Alternative OS Development Partition Standard */
#define PART_AOPDS 0x7F

typedef struct partitions {
	list_node header;
	device_t *dev;
	partition_t partition;
} partitions_t;

typedef struct volumes {
	list_node header;
	/* Volume data */
	volume_t volume;
	/* Pointer to opaque context */
	void *opaque;
} volumes_t;

/*
 * A = (c x N_heads + h) x N_sectors + (s-1)
 *
 * Where A is the LBA logical address, c is the cylinder number,
 * h is the head number, s is the sector number, N_heads is the number of heads per cylinder,
 * and N_sectors is the number of sectors per track (i.e. on 1 platter only).
 * A cylinder is a set of tracks that are at the same distance from the spindle on all platters.
 */
static inline uint32_t lba_from_chs(uint16_t c, uint8_t h, uint8_t s, uint8_t heads_per_cylinder,
				    uint16_t sectors_per_track)
{
	return (uint32_t) ((c * heads_per_cylinder + h) * sectors_per_track + (s - 1));
}

#endif
