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

#ifndef _BLK_IOCTL_H_
#define _BLK_IOCTL_H_

#include <diegos/ioctl.h>

/*
 * Block device I/O control commands need 1 unsigned in the input buffer
 * to select the disk drive.
 * A value of 0 selects the first drive, 1 the second, and so on.
 */
enum blk_ioctrl {
	/* Retrieve the block device's geometry as Cylinders, Heads, Sectors; 3 unsigned */
	BLK_GET_GEOM = IOCTL_IOR('b', 1, 3),
	/* Retrieve the block device's size (in sectors) as one LBA value;  1 unsigned */
	BLK_GET_LBA = IOCTL_IOR('b', 2, 1),
	/* Retrieve the block device sector size (in bytes);  1 unsigned */
	BLK_GET_SEC = IOCTL_IOR('b', 3, 1)
};

#endif
