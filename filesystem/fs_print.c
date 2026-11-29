/*
 * FAT File System
 *
 * Copyright (C) 2019 - 2026 Diego Gallizioli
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
#include <string.h>
#include <fs/fs_dump.h>

void print_BPB(struct BPB *BootParamBlock)
{
	struct BPB *PB = BootParamBlock;
	uint16_t temp;
	uint32_t temp32;

	if (!PB)
		return;

	printf("=========== Boot Parameter Block ============\n");
	printf("+--------------------------------------------\n");
	printf("| jump code ................ %#2X %#2X %#2X\n",
	       PB->BS_jmpBoot[0], PB->BS_jmpBoot[1], PB->BS_jmpBoot[2]);
	printf("| OEM ...................... %8.8s\n", PB->BS_OEMName);
	memcpy(&temp, PB->BPB_BytsPerSec, sizeof(temp));
	printf("| Bytes per Sector ......... %u\n", temp);
	printf("| Sectors per Cluster ...... %u\n", PB->BPB_SecPerClus);
	memcpy(&temp, PB->BPB_RsvdSecCnt, sizeof(temp));
	printf("| Reserved Sectors ......... %u\n", temp);
	printf("| FAT number ............... %u\n", PB->BPB_NumFATs);
	memcpy(&temp, PB->BPB_RootEntCnt, sizeof(temp));
	printf("| Root directory entries ... %u\n", temp);
	memcpy(&temp, PB->BPB_TotSec16, sizeof(temp));
	printf("| Total sectors ............ %u\n", temp);
	printf("| Media type ............... %#2X\n", PB->BPB_Media & 0xFF);
	memcpy(&temp, PB->BPB_FATSz16, sizeof(temp));
	printf("| FAT size in sectors ...... %u\n", temp);
	memcpy(&temp, PB->BPB_SecPerTrk, sizeof(temp));
	printf("| Sectors per track ........ %u\n", temp);
	memcpy(&temp, PB->BPB_NumHeads, sizeof(temp));
	printf("| Number of heads .......... %u\n", temp);
	memcpy(&temp32, PB->BPB_HiddSec, sizeof(temp32));
	printf("| Hidden sectors ........... %u\n", temp32);
	memcpy(&temp32, PB->BPB_TotSec32, sizeof(temp32));
	printf("| Total sectors (32 bit) ... %u\n", temp32);
	printf("| Drive number ............. %u\n", PB->BS_DrvNum & 0xFF);
	printf("| Boot Signature ........... %#2X\n", PB->BS_BootSig);
	memcpy(&temp32, PB->BS_VolID, sizeof(temp32));
	printf("| Volume ID ................ %8X\n", temp32);
	printf("| Volume label ............. %11.11s\n", PB->BS_VolLab);
	printf("| File System Type ......... %8.8s\n", PB->BS_FilSysType);
	printf("| Boot Signature ........... %#Xx %#2X\n", PB->boot_signature[0],
	       PB->boot_signature[1]);
	printf("+--------------------------------------------\n");
}

void print_MBR(struct MBR *BootParamBlock)
{
	unsigned i = 0;
	struct MBR_partition_entry *cursor = BootParamBlock->partitions;

	if (!cursor)
		return;

	printf("+-----------------------------------------"
	       " MBR Partition entries " "-----------------------------------------+\n");
	printf("|                                         "
	       "                       " "                                         |\n");
	while (cursor < BootParamBlock->partitions + 4) {
		printf("| %c%u) Type 0x%.2X Status 0x%.2X  CHS(%4u/%3u/%2u) -> CHS(%4u/%3u/%2u)"
		       " first LBA %10u sectors %10u |\n",
		       (cursor->status & 0x80) ? '*' : ' ',
		       i,
		       cursor->type,
		       (uint8_t) cursor->status,
		       ((int)(cursor->CHS_first_sector[1] & 0xc0) << 2) +
		       cursor->CHS_first_sector[2],
		       cursor->CHS_first_sector[0],
		       cursor->CHS_first_sector[1] & 0x3f,
		       ((int)(cursor->CHS_last_sector[1] & 0xc0) << 2) +
		       cursor->CHS_last_sector[2],
		       cursor->CHS_last_sector[0],
		       cursor->CHS_last_sector[1] & 0x3f,
		       cursor->LBA_first_sector, cursor->num_of_sectors);
		++i;
		++cursor;
	}
	printf("|                                         "
	       "                       " "                                         |\n");
	printf("+-----------------------------------------"
	       "-----------------------" "-----------------------------------------+\n");
}
