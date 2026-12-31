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

#include "mkimg.h"
#include "fat_format.h"

int mkimg(const char *image,
	  const char *bootsec, const char *diegos, const struct MBR_partition_entry *table)
{
	FILE *mbr, *os;
	struct MBR buffer;
	char osbuffer[DEF_BLOCK_SIZE];
	FILE *ctx;
	size_t retcode;
	int iretcode;
	unsigned i;
	struct FATPartition fat;

	if (!image || !bootsec || !diegos || !table)
		return -1;

	ctx = fopen(image, "wb");
	if (!ctx)
		return -1;

	mbr = fopen(bootsec, "rb");
	if (!mbr) {
		fclose(ctx);
		return -1;
	}

	retcode = fread(&buffer, sizeof(buffer), 1, mbr);
	fclose(mbr);

	if (retcode != 1) {
		fclose(ctx);
		return -1;
	}

	memcpy(buffer.partitions, table, sizeof(buffer.partitions));

	if (1 != fwrite((const char *)&buffer, sizeof(buffer), 1, ctx)) {
		fclose(ctx);
		return -1;
	}

	iretcode = MBR_get_active_partition(&buffer);
	if (iretcode < 0) {
		fclose(ctx);
		return -1;
	}

	if (buffer.partitions[iretcode].type != PART_AOPDS) {
		fclose(ctx);
		return -1;
	}

	os = fopen(diegos, "rb");
	if (!os) {
		fclose(ctx);
		return -1;
	}

	for (iretcode = 0; iretcode < 4; iretcode++) {
		if (buffer.partitions[iretcode].type == PART_AOPDS) {
			fseek(ctx, DEF_BLOCK_SIZE * buffer.partitions[iretcode].LBA_first_sector,
			      SEEK_SET);
			for (i = 0; i < buffer.partitions[iretcode].num_of_sectors; i++) {
				fread(osbuffer, sizeof(osbuffer), 1, os);
				fwrite(osbuffer, sizeof(osbuffer), 1, ctx);
			}
			fseek(os, 0, SEEK_SET);
		} else if (buffer.partitions[iretcode].type == PART_FAT16_1) {
			fat.secpercluster = 0;
			fat.startsector = buffer.partitions[iretcode].LBA_first_sector;
			fat.endsector =
			    fat.startsector + buffer.partitions[iretcode].num_of_sectors - 1;
			fat.reservedsectors = 1;
			memset(fat.label, ' ', sizeof(fat.label));
			if (FAT_format(ctx, &fat)) {
				fclose(os);
				fclose(ctx);
				return -1;
			}
		}
	}

	fclose(os);
	fclose(ctx);

	return 0;
}
