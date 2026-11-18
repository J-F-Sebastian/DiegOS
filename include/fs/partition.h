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

#ifndef _PARTITION_H_
#define _PARTITION_H_

#include <stdint.h>

/*
 *  partition name is
 *
 *  - controller name up to 11 characters including the unit number
 *  - 'd' followed by the drive number 0 to 9
 *  - 'p' followed by the partition number 0 to 9 (optional)
 *
 * the 3 items are separated by a slash '/'
 *
 *  example: "ide0/d0/p0" is the first partition of the first drive of the first IDE controller
 *  example: "sata1/d2/p3" is the fourth partition of the third drive of the second SATA controller
 *  example: "fdc0/d0/p0" is the first partition of the first drive of the first floppy controller
 */

#define PART_NAME_LEN (11 + 1 + 1 + 1 + 1 + 1 + 1)

typedef struct partition {
	char name[PART_NAME_LEN + 1];
	uint8_t disk_no;
	uint8_t partition_no;
	uint32_t start_sector;
	uint32_t end_sector;
} partition_t;

typedef struct partition_cdp {
	char controller[12];
	uint8_t disk;
	uint8_t partition;
} partition_cdp_t;

/**
 * partition_name2cdp converts a partition name into controller, disk,
 * and partition components.
 *
 * PARAMETERS IN
 * const char *partname - partition name
 *
 * PARAMETERS OUT
 * partition_cdp_t *cdp - pointer to the cdp structure receiving the controller,
 * disk, and partition values
 *
 * RETURNS
 * EOK on success
 * EINVAL if partname or cdp is null
 * ENAMETOOLONG if partname or the controller name exceeds its limit
 * ESYNTAX if partname does not use the partition name syntax
 */
int partition_name2cdp(const char *partname, partition_cdp_t * cdp);

/**
 * partition_cdp2name builds a partition name from controller, disk,
 * and partition components.
 *
 * PARAMETERS IN
 * const partition_cdp_t *cdp - pointer to the cdp structure containing the controller,
 * disk, and partition values
 *
 * PARAMETERS OUT
 * char *partname - buffer receiving the partition name
 *
 * RETURNS
 * EOK on success
 * EINVAL if cdp or partname is null
 */
int partition_cdp2name(const partition_cdp_t * cdp, char *partname);

#endif
