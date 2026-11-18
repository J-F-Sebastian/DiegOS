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

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <diegos/kernel.h>
#include <fs/fs.h>
#include <fs/bpb_data.h>
#include <fs/mbr_data.h>
#include <fs/fs_dump.h>

#include "disk_access.h"
#include "fat.h"
#include "fs_private.h"

static LIST_STATIC_INIT(partitions_list);
static LIST_STATIC_INIT(volumes_list);

#if 0
static void test(void)
{
	int status = EOK;
	int retcode;
	partition_t *part = list_head(&partitions_list);
	device_t *dev = part->dev;
	static char buffer[512], compare[512];
	unsigned i = 0;
	unsigned j;

	while (i < 2880) {
		status = device_io_rq_lock(dev);
		if (status != EOK) {
			printf("%s ERROR 1 sector %d\n", __FUNCTION__, i);
			return;
		}

		for (j = 0; j < 8; j++, i++) {
			memset(buffer, (0x21 + i) & 0xFF, sizeof(buffer));
			status = device_io_rq_add_read(dev, buffer, sizeof(buffer), i, 1);
			if (status != EOK) {
				device_io_rq_unlock(dev);
				printf("%s ERROR 2 sector %d\n", __FUNCTION__, i);
				return;
			}
			status = device_io_rq_add_write(dev, compare, sizeof(compare), i, 1);
			if (status != EOK) {
				device_io_rq_unlock(dev);
				printf("%s ERROR 3 sector %d\n", __FUNCTION__, i);
				return;
			}
		}

		status = device_io_rq_commit(dev, &retcode);

		if (status != EOK) {
			printf("%s ERROR 4 sector %d\n", __FUNCTION__, i);
		}

		if (retcode != EOK) {
			printf("%s ERROR 5 sector %d\n", __FUNCTION__, i);
		}

		status = device_io_rq_unlock(dev);

		if (status != EOK) {
			printf("%s ERROR 6 sector %d\n", __FUNCTION__, i);
		}

		if (memcmp(buffer, compare, sizeof(compare))) {
			printf("%s ERROR 7 sector %d\n", __FUNCTION__, i);
		}
	}
}
#endif

int fs_search_for_partitions(device_t *dev, unsigned dsk)
{
	int status = EOK;
	int retcode;
	partitions_t *partpriv;
	unsigned part_counter = 0, i;
	char buffer[512];
	struct BPB *pbpb;
	struct MBR *pmbr;

	status = device_io_rq_lock(dev);
	if (status != EOK) {
		return (status);
	}

	status = device_io_rq_add_read(dev, buffer, sizeof(buffer), 0, dsk);
	if (status != EOK) {
		device_io_rq_unlock(dev);
		return (status);
	}

	status = device_io_rq_commit(dev, &retcode);
	device_io_rq_unlock(dev);

	if (status != EOK || retcode != EOK) {
		return (status == EOK) ? (retcode) : (status);
	}

	/*
	 * Look for MBR or a boot floppy
	 */
	pbpb = (struct BPB *)buffer;
	if ((pbpb->boot_signature[0] == (char)0x55) &&
	    (pbpb->boot_signature[1] == (char)0xAA) &&
	    (strncmp(pbpb->BS_FilSysType, "FAT16.1 ", sizeof(pbpb->BS_FilSysType)) == 0)) {
		/* Floppy disk image with FAT16.1 file system */
		partpriv = malloc(sizeof(*partpriv));
		if (!partpriv) {
			return (ENOMEM);
		}

		partpriv->dev = dev;
		partpriv->partition.drive_no = dsk;
		partpriv->partition.partition_no = part_counter++;
		partpriv->partition.start_sector = 1;
		partpriv->partition.end_sector = dev->bdrv->block_count - 1;
		snprintf(partpriv->partition.name,
			 sizeof(partpriv->partition.name),
			 "%s/d%d/p%d",
			 dev->header.name,
			 partpriv->partition.drive_no, partpriv->partition.partition_no);

		if (EOK != list_append(&partitions_list, &partpriv->header)) {
			free(partpriv);
			return (EPERM);
		}
		//printf("Add %s file system is %8.8s OS is %8.8s\n", part->name,
		//     pbpb->BS_FilSysType, pbpb->BS_OEMName);
		printf("Add %s\n", partpriv->partition.name);
	} else {
		/*
		 * parse MBR
		 */
		pmbr = (struct MBR *)buffer;
		if ((pmbr->boot_signature[0] == (char)0x55) &&
		    (pmbr->boot_signature[1] == (char)0xAA)) {
			for (i = 0; i < NELEMENTS(pmbr->partitions); i++) {

				partpriv = malloc(sizeof(*partpriv));
				if (!partpriv) {
					return (ENOMEM);
				}

				if (pmbr->partitions[i].type == PART_FAT16_1) {
					/* FAT16.1 partition */
					partpriv->dev = dev;
					partpriv->partition.drive_no = dsk;
					partpriv->partition.partition_no = part_counter++;
					partpriv->partition.start_sector =
					    pmbr->partitions[i].LBA_first_sector;
					partpriv->partition.end_sector =
					    partpriv->partition.start_sector +
					    pmbr->partitions[i].num_of_sectors - 1;
					snprintf(partpriv->partition.name,
						 sizeof(partpriv->partition.name), "%s/d%d/p%d",
						 dev->header.name, partpriv->partition.drive_no,
						 partpriv->partition.partition_no);

					if (EOK != list_append(&partitions_list, &partpriv->header)) {
						free(partpriv);
						return (EPERM);
					}
					//printf("Add %s file system is %8.8s", part->name,
					//       "FAT16.1");
					printf("Add %s", partpriv->partition.name);
					if (pmbr->partitions[i].status & 0x80) {
						printf(", ACTIVE\n");
					} else {
						putchar('\n');
					}
				} else if (pmbr->partitions[i].type == PART_AOPDS) {
					/* DiegOS boot partition */
					partpriv->dev = dev;
					partpriv->partition.drive_no = dsk;
					partpriv->partition.partition_no = part_counter++;
					partpriv->partition.start_sector =
					    pmbr->partitions[i].LBA_first_sector;
					partpriv->partition.end_sector =
					    partpriv->partition.start_sector +
					    pmbr->partitions[i].num_of_sectors - 1;

					snprintf(partpriv->partition.name,
						 sizeof(partpriv->partition.name),
						 "%s/d%d/p%d",
						 dev->header.name,
						 partpriv->partition.drive_no,
						 partpriv->partition.partition_no);

					if (EOK != list_append(&partitions_list, &partpriv->header)) {
						free(partpriv);
						return (EPERM);
					}

					printf("Add %s, DiegOS boot partition",
					       partpriv->partition.name);
					/* Error !!! */
					if ((pmbr->partitions[i].status & 0x80) == 0) {
						printf(", NOT ACTIVE?\n");
					} else {
						putchar('\n');
					}
				}
			}
		}
	}

	return 0;
}

int fs_mount_all_partitions()
{
	partitions_t *part;
	volumes_t *vol;
	char letter = 'A';
	void *ctx;
	struct FATVolume fatvol;

	if (list_count(&partitions_list) == 0)
		return (EOK);

	part = list_head(&partitions_list);
	while (part) {
		/*
		 * Try mounting FAT16.1
		 */
		if ((disk_init(part->partition.name, &ctx) == EOK) &&
		    (FAT_mount(ctx, part->partition.start_sector, &fatvol) == EOK)) {
			/* Floppy disk image with FAT16.1 file system */
			vol = malloc(sizeof(*vol));
			if (!vol) {
				return (ENOMEM);
			}

			vol->volume.partition = &part->partition;
			vol->volume.flags = VOLUME_IS_MOUNTED | VOLUME_IS_VALID;
			vol->volume.mount_letter = letter++;

			if (EOK != list_append(&volumes_list, &vol->header)) {
				free(vol);
				return (EPERM);
			}
			printf("Mount volume %c on %s file system is FAT16.1\n",
			       vol->volume.mount_letter, part->partition.name);
		}
		part = (partitions_t *) (part->header.next);
	}

	return 0;
}

int fs_get_partition(const char *name, partition_t *part)
{
	partitions_t *cursor;

	if (!name || !part)
		return (EINVAL);

	if (list_count(&partitions_list) == 0)
		return (EEXIST);

	cursor = list_head(&partitions_list);
	while (cursor) {
		if (strncmp(cursor->partition.name, name, sizeof(cursor->partition.name)) == 0) {
			*part = cursor->partition;
			return (EOK);
		}
		cursor = (partitions_t *) (cursor->header.next);
	}

	return (EEXIST);
}

int fs_get_volume(const char letter, volume_t *vol)
{
	volumes_t *cursor;

	if (!vol)
		return (EINVAL);

	if (list_count(&volumes_list) == 0)
		return (EEXIST);

	cursor = list_head(&volumes_list);
	while (cursor) {
		if (cursor->volume.mount_letter == letter) {
			*vol = cursor->volume;
			return (EOK);
		}
		cursor = (volumes_t *) (cursor->header.next);
	}

	return (EEXIST);
}

static char *flags2str(int flags)
{
	static char buffer[41] = "is ";

	if (flags & VOLUME_IS_READONLY)
		strcat(buffer, "read-only, ");
	else
		strcat(buffer, "read-write, ");

	if (flags & VOLUME_IS_DIRTY)
		strcat(buffer, "dirty, ");
	else
		strcat(buffer, "clean, ");

	if (flags & VOLUME_IS_VALID)
		strcat(buffer, "valid, ");
	else
		strcat(buffer, "invalid, ");

	if (flags & VOLUME_IS_MOUNTED)
		strcat(buffer, "mounted ");
	else
		strcat(buffer, "not mounted ");

	if (!flags)
		strcat(buffer, "in an unknown state ");

	return buffer;
}

void dump_volumes_list()
{
	volumes_t *vol;

	printf("\n--- VOLUMES LIST ----------------------------------------------\n");
	if (list_count(&volumes_list)) {
		vol = list_head(&volumes_list);
		while (vol) {
			printf("\nVolume %c %s on partition %s",
			       vol->volume.mount_letter,
			       flags2str(vol->volume.flags), vol->volume.partition->name);
			vol = (volumes_t *) (vol->header.next);
		}
	}
	printf("\n-----------------------------------------------------------------\n");
}

void dump_partitions_list()
{
	partitions_t *part;

	printf("\n--- PARTITIONS LIST ---------------------------------------------\n");
	if (list_count(&partitions_list)) {
		part = list_head(&partitions_list);
		while (part) {
			printf("\nPartition %s on disk %u (%s)",
			       part->partition.name,
			       part->partition.drive_no, part->dev->header.name);
			part = (partitions_t *) (part->header.next);
		}
	}
	printf("\n-----------------------------------------------------------------\n");
}
