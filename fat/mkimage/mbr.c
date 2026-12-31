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
#include <stdlib.h>
#include <string.h>

#include "mbr.h"

int MBR_get_active_partition(struct MBR *mbr)
{
	int i;
	struct MBR_partition_entry *cursor;

	if (!mbr)
		return -1;

	for (i = 0, cursor = mbr->partitions; i < 4; i++, cursor++) {
		/* Active partition status is 0x80 */
		if (cursor->status == '\x80')
			break;
	}

	return (i < 4) ? i : -1;
}

int MBR_get_partition_entry(struct MBR *mbr, int partnum, struct MBR_partition_entry *entry)
{
	if (!mbr || (partnum < 0) || (partnum > 3) || !entry)
		return -1;

	*entry = mbr->partitions[partnum];

	return 0;
}
