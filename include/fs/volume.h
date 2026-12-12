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

#ifndef _VOLUME_H_
#define _VOLUME_H_

#include <fs/partition.h>

enum {
	VOLUME_IS_MOUNTED = 0x01,
	VOLUME_IS_READONLY = 0x02,
	VOLUME_IS_DIRTY = 0x04,
	VOLUME_IS_VALID = 0x08
};

typedef struct volume {
	/* Pointer to a partition structure */
	partition_t *partition;
	/* Pointer to opaque context */
	void *opaque;
	/* Volume flags (see enum above) */
	int flags;
	/* The mount point letter */
	char mount_letter;
} volume_t;

#endif
