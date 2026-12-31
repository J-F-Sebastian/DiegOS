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

#include <string.h>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>

#include "fat_data.h"
#include "fat_format.h"
#include "fat_names.h"
#include "fat_internals.h"

#define MAX_CLUSTERS 65524U
/* default to 1 reserved sector */
#define RES_SECTORS  1U
/* default to 2 FATs */
#define NUM_FATS     2U
/* default block (sector) size */
#define BLOCK_SIZE   512U
/*
 * Higher values are possible but not recommended
 * unless the storage media is very large, files are very large,
 * or the storage media will perform better with larger clusters.
 * This holds true for NAND flash, where the erase block size is
 * usually 128k or 256k.
 */
#define MAX_CLUS_SIZE 32768U

static uint8_t compute_secperclus(uint16_t bytes_per_sector, uint32_t sectors)
{
	uint8_t retval = 1;
	unsigned clusters = MAX_CLUSTERS;

	/*
	 * Do not take into account the FAT area now.
	 * Loop until the clusters can address all sectors
	 */
	while (retval && ((clusters * retval) < sectors)) {
		retval += retval;
		if ((retval * bytes_per_sector) > MAX_CLUS_SIZE) {
			retval = 0;
			break;
		}
	}

	/*
	 * if retval is nul, sectors are too much to be addressed, or the cluster size exceeds 32k
	 */
	return retval;
}

int FAT_format(FILE *ctx, struct FATPartition *part)
{
	struct FATVolume newvolume;
	struct FAT *volumeid;
	uint32_t sectors = part->endsector - part->startsector + 1;
	uint8_t check;
	uint32_t TmpVal1, TmpVal2, FATSz;
	char buffer[BLOCK_SIZE];
	unsigned i, j, k;

	if (!ctx || !part)
		return -1;

	if (part->reservedsectors < RES_SECTORS)
		return -1;

	for (i = 0; i < sizeof(part->label); i++)
		if (FAT_check_character(part->label[i]))
			return -1;

	if (!part->secpercluster) {
		part->secpercluster =
		    compute_secperclus(BLOCK_SIZE, sectors - part->reservedsectors);
		if (!part->secpercluster)
			return -1;
	} else {
		for (check = 1; check; check += check)
			if (part->secpercluster == check)
				break;

		if (!check)
			return -1;

		if (part->secpercluster * BLOCK_SIZE > MAX_CLUS_SIZE)
			return -1;
	}

	memcpy(newvolume.PB.OEMName, "DiegOS  ", sizeof(newvolume.PB.OEMName));
	newvolume.PB.BytsPerSec = BLOCK_SIZE;
	newvolume.PB.SecPerClus = part->secpercluster;
	newvolume.PB.ResvdSecCnt = part->reservedsectors;
	newvolume.PB.NumFATs = NUM_FATS;
	newvolume.PB.TotSec = sectors;

	TmpVal1 = sectors - newvolume.PB.ResvdSecCnt;
	TmpVal2 = (256 * newvolume.PB.SecPerClus) + newvolume.PB.NumFATs;
	FATSz = (TmpVal1 + (TmpVal2 - 1)) / TmpVal2;
	newvolume.PB.FATSz16 = FATSz & UINT16_MAX;

	newvolume.PB.HiddSec = 0;
	newvolume.PB.VolID = (uint32_t) time(0);
	memset(newvolume.PB.VolLab, ' ', sizeof(newvolume.PB.VolLab));
	strncpy(newvolume.PB.VolLab, part->label, sizeof(newvolume.PB.VolLab));
	memset(newvolume.PB.FilSysType, 0, sizeof(newvolume.PB.FilSysType));
	memcpy(newvolume.PB.FilSysType, "FAT16.1 ", sizeof(newvolume.PB.FilSysType));
	newvolume.PB.RootClus = 2;
	newvolume.PB.Flags = 0;

	/*
	 * A FAT file system volume is composed of three basic regions,
	 * which are laid out in this order on the volume:
	 *
	 * 0 – Reserved Region
	 * 1 – FAT Region
	 * 2 – File and Directory Data Region
	 */

	fseek(ctx, part->startsector * BLOCK_SIZE, SEEK_SET);

	/* Reserved Region */
	memset(buffer, 0, sizeof(buffer));
	memcpy(buffer, &newvolume.PB, sizeof(newvolume.PB));
	if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
		goto terminate;

	memset(buffer, 0x00, sizeof(buffer));
	for (i = 1; i < newvolume.PB.ResvdSecCnt; i++)
		if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
			goto terminate;

	/* FAT Region */
	for (j = 0; j < newvolume.PB.NumFATs; j++) {
		memset(buffer, 0, sizeof(buffer));
		buffer[0] = '\x00';
		buffer[1] = '\xFF';
		buffer[2] = '\xFF';
		buffer[3] = '\xFF';
		buffer[newvolume.PB.RootClus * 2] = '\xFF';
		buffer[newvolume.PB.RootClus * 2 + 1] = '\xFF';
		if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
			goto terminate;

		memset(buffer, 0, sizeof(buffer));
		for (i = 1; i < newvolume.PB.FATSz16; i++)
			if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
				goto terminate;
	}

	/* Data Region */
	k = part->startsector + newvolume.PB.ResvdSecCnt;
	k += newvolume.PB.NumFATs * newvolume.PB.FATSz16;

	/*
	 * blank data area
	 */
	memset(buffer, 0, sizeof(buffer));
	while (k < part->endsector + 1) {
		if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
			goto terminate;
		++k;
	}

	k = part->startsector + newvolume.PB.ResvdSecCnt;
	k += newvolume.PB.NumFATs * newvolume.PB.FATSz16;
	k += (newvolume.PB.RootClus - 2) * newvolume.PB.SecPerClus;

	/*
	 * Create VOLUME ID file in the root directory
	 */
	memset(buffer, 0, sizeof(buffer));
	volumeid = (struct FAT *)buffer;
	volumeid->DIR_Attr = ATTR_VOLUME_ID;
	memset(volumeid->DIR_Name, ' ', sizeof(volumeid->DIR_Name));
	memcpy(volumeid->DIR_Name, newvolume.PB.VolLab, sizeof(newvolume.PB.VolLab));
	FAT_update_timestamps(volumeid, FAT_TS_CREATE);

	/*
	 * Write the Volume ID
	 */
	if (fseek(ctx, k * BLOCK_SIZE, SEEK_SET))
		goto terminate;

	if (1 != fwrite(buffer, sizeof(buffer), 1, ctx))
		goto terminate;

	return 0;

 terminate:
	return -1;
}
