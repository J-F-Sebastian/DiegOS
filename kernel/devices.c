/*
 * DiegOS Operating System source code
 *
 * Copyright (C) 2012 - 2015 Diego Gallizioli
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
#include <libs/list.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <diegos/kernel.h>
#include <diegos/devices.h>
#include <diegos/drivers_ioctl.h>

#include "kprintf.h"
#include "kernel_private.h"
#include "disks_private.h"

typedef struct device_int {
	list_node header;
	device_t dv;
} device_int_t;

struct device_search {
	device_int_t *current;
	unsigned type;
};

static LIST_STATIC_INIT(device_list);

static unsigned devices_count[DEV_TYPE_MAX] = { 0 };

static device_int_t *lookup_name(const char *name)
{
	device_int_t *nn = list_head(&device_list);
	int retval;

	while (nn) {
		retval = strncmp(nn->dv.header.name, name, sizeof(nn->dv.header.name));

		/*
		 * Device list is sorted.
		 * If retval is negative, name is greater than the nn device name.
		 * If retval is positive, we went beyond the search limit, return NULL.
		 * If retval is 0, we found the correct device
		 */
		if (retval < 0) {
			nn = (device_int_t *) nn->header.next;
		} else if (0 == retval) {
			return (nn);
		} else {
			return (NULL);
		}
	}

	return (NULL);
}

static STATUS insert_device(device_int_t *dev)
{
	device_int_t *prev = list_head(&device_list);
	int retval;

	while (prev) {
		retval = strncmp(prev->dv.header.name,
				 dev->dv.header.name, sizeof(prev->dv.header.name));

		if (retval < 0) {
			prev = (device_int_t *) prev->header.next;
		} else {
			return (list_add(&device_list, prev->header.prev, &dev->header));
		}
	}

	/*
	 * If the loop exited, we need to add the device at the end
	 */
	return (list_append(&device_list, &dev->header));
}

BOOL init_devices_lib()
{
	return (TRUE);
}

void start_devices_lib()
{
	device_int_t *ptr = list_head(&device_list);
	static int ui = FALSE;
	unsigned counter = 0;
	driver_header_t *hdev;
	device_header_t *hdrv;
	device_t **diskdev = NULL;
	device_t *diskret = NULL;
	unsigned i = 0;
	unsigned j, diskcount = 0;

	if (devices_count[DEV_TYPE_BLOCK]) {
		diskdev = calloc(devices_count[DEV_TYPE_BLOCK], sizeof(*diskdev));
		if (!diskdev) {
			kernel_panic("Failed allocating memory for disks");
			return;
		}
	}

	/*
	 * Now loop and start drivers.
	 */
	while (ptr) {
		hdev = device_driver_header(&ptr->dv);
		hdrv = device_header(&ptr->dv);

		switch (ptr->dv.header.type) {
		case DEV_TYPE_CHAR:
			if (hdev->start_fn(hdrv->unitno)) {
				kerrprintf("Failed starting %s\n", ptr->dv.header.name);
			} else {
				counter++;
			}
			break;
		case DEV_TYPE_BLOCK:
			if (hdev->start_fn(hdrv->unitno)) {
				kerrprintf("Failed starting %s\n", ptr->dv.header.name);
			} else {
				counter++;
				diskdev[i++] = &ptr->dv;
			}
			break;

		case DEV_TYPE_TXT_UI:
			/* FALLTHRU */
		case DEV_TYPE_GFX_UI:
			if (ui) {
				kerrprintf("Multiple UI not supported for %s\n",
					   ptr->dv.header.name);
				kerrprintf("Skipped starting %s\n", ptr->dv.header.name);
			} else {
				if (hdev->start_fn(hdrv->unitno)) {
					kerrprintf("Failed starting %s\n", ptr->dv.header.name);
				} else {
					ui = TRUE;
					counter++;
				}
			}
			break;

		default:
			kerrprintf("Unknown device type for %s\n", ptr->dv.header.name);
			break;
		}
		ptr = (device_int_t *) ptr->header.next;
	}

	kmsgprintf("%u devices started\n", counter);

	if (diskdev) {
		while (i--) {
			for (j = 0; j < DISKS_PER_CONTROLLER_MAX; j++) {
				diskret = disk_create(diskdev[i], j);
				if (diskret) {
					kmsgprintf("Disk %s created\n", diskret->header.name);
					counter++;
					diskcount++;
				}
			}
		}
		free(diskdev);
	}

	kmsgprintf("%u disks found\n", diskcount);
}

/*
 * Public section
 */
device_t *device_create(const void *inst, unsigned unitno)
{
	device_int_t *tmp;
	driver_header_t *cmn = (driver_header_t *) inst;
	char temp[DEV_NAME_LEN + 1];
	unsigned type;
	unsigned drvtype;
	int retcode;

	if (!inst) {
		return (NULL);
	}

	retcode = cmn->init_fn(unitno);
	if (EOK != retcode) {
		if (ENXIO != retcode) {
			kerrprintf("Driver %s[%u] failed to init with error %d\n", cmn->name,
				   unitno, retcode);
		} else {
			kerrprintf("Driver %s does not support unit %u.\n", cmn->name, unitno);
		}
		return (NULL);
	}

	drvtype = cmn->status_fn(unitno);
	drvtype &= (DRV_IS_CHAR | DRV_IS_BLOCK | DRV_IS_NET | DRV_IS_TXT_UI | DRV_IS_GFX_UI);

	switch (drvtype) {
	case DRV_IS_NET:
		/* FALLTRHU */
	case DRV_IS_CHAR:
		type = DEV_TYPE_CHAR;
		break;

	case DRV_IS_BLOCK:
		type = DEV_TYPE_BLOCK;
		break;

	case DRV_IS_TXT_UI:
		type = DEV_TYPE_TXT_UI;
		break;

	case DRV_IS_GFX_UI:
		type = DEV_TYPE_GFX_UI;
		break;

	default:
		kerrprintf("Unknown driver type for %s or bad type format %#x\n",
			   cmn->name, drvtype);
		return (NULL);
	}

	snprintf(temp, sizeof(temp), "%.11s%1u", cmn->name, unitno);
	tmp = lookup_name(temp);

	if (tmp) {
		kerrprintf("Device %s already in list, skipping ...\n", temp);
		return (NULL);
	}

	tmp = calloc(1, sizeof(*tmp));

	if (!tmp) {
		kerrprintf("Out of memory for device %s\n", temp);
		return (NULL);
	}

	memcpy(tmp->dv.header.name, temp, sizeof(tmp->dv.header.name));
	tmp->dv.header.unitno = unitno;
	tmp->dv.header.type = type;
	if (type == DEV_TYPE_BLOCK) {
		device_as_block(&tmp->dv)->drv = (void *)inst;
	} else {
		device_as_stream(&tmp->dv)->drv = (void *)inst;
	}

	if (EOK != insert_device(tmp)) {
		kerrprintf("Device %s failed list insertion\n", temp);
		free(tmp);
		return (NULL);
	}

	kmsgprintf("Created device %s\n", temp);

	devices_count[type]++;

	return (&tmp->dv);
}

int device_set_access(device_t *dev, device_write_fn wfn, device_read_fn rfn)
{
	if (!dev || (dev->header.type == DEV_TYPE_BLOCK)) {
		return (EINVAL);
	}

	if (wfn && dev->sdev.write_fn) {
		return (EINVAL);
	}

	if (rfn && dev->sdev.read_fn) {
		return (EINVAL);
	}

	dev->sdev.write_fn = wfn;
	dev->sdev.read_fn = rfn;

	return (EOK);
}

device_t *device_lookup(const char *drvname, unsigned unitno)
{
	char temp[DEV_NAME_LEN + 1];
	device_int_t *retval;

	if (!drvname) {
		errno = EINVAL;
		return (NULL);
	}

	snprintf(temp, sizeof(temp), "%.11s%1u", drvname, unitno);

	retval = lookup_name(temp);

	return ((retval) ? (&retval->dv) : (NULL));
}

device_t *device_lookup_name(const char *devname)
{
	device_int_t *retval;

	if (!devname) {
		errno = EINVAL;
		return (NULL);
	}

	retval = lookup_name(devname);

	return ((retval) ? (&retval->dv) : (NULL));
}

device_t *device_get_first(uint64_t *search)
{
	device_int_t *retval;
	struct device_search *search_ptr = (struct device_search *)search;

	if (!search) {
		errno = EINVAL;
		return (NULL);
	}

	retval = list_head(&device_list);

	search_ptr->current = retval;
	search_ptr->type = DEV_TYPE_MAX;

	return ((retval) ? (&retval->dv) : (NULL));
}

device_t *device_get_first_of_type(uint64_t *search, unsigned type)
{
	device_int_t *retval;
	struct device_search *search_ptr = (struct device_search *)search;

	if (!search) {
		errno = EINVAL;
		return (NULL);
	}

	if (type >= DEV_TYPE_MAX) {
		errno = EINVAL;
		return (NULL);
	}

	retval = list_head(&device_list);

	if (type == DEV_TYPE_MAX) {
		search_ptr->current = retval;
		search_ptr->type = type;
		return ((retval) ? (&retval->dv) : (NULL));
	}

	while (retval) {
		if (retval->dv.header.type == type) {
			search_ptr->current = retval;
			search_ptr->type = type;
			return (&retval->dv);
		}
		retval = (device_int_t *) retval->header.next;
	}

	search_ptr->current = NULL;
	search_ptr->type = type;

	return (NULL);
}

device_t *device_get_next(uint64_t *search)
{
	device_int_t *retval;
	struct device_search *search_ptr = (struct device_search *)search;

	if (!search) {
		errno = EINVAL;
		return (NULL);
	}

	if (search_ptr->current == NULL) {
		return (NULL);
	}

	if (search_ptr->type != DEV_TYPE_MAX) {
		while (search_ptr->current) {
			retval = (device_int_t *) search_ptr->current->header.next;
			if (!retval) {
				search_ptr->current = NULL;
				return (NULL);
			}
			if (retval->dv.header.type == search_ptr->type) {
				search_ptr->current = retval;
				return (&retval->dv);
			}
			search_ptr->current = retval;
		}
		return (NULL);
	} else {
		retval = (device_int_t *) search_ptr->current->header.next;
		search_ptr->current = retval;
		return ((retval) ? (&retval->dv) : (NULL));
	}
}

unsigned device_get_count(unsigned type)
{
	if (type > DEV_TYPE_MAX) {
		errno = EINVAL;
		return (0);
	}

	return ((type < DEV_TYPE_MAX) ? devices_count[type] : list_count(&device_list));
}

device_t *disk_create(device_t *dev, unsigned diskno)
{
	device_int_t *tmp;
	block_driver_t *bdrv;
	char temp[DEV_NAME_LEN + 1];
	unsigned buffer;

	if (!dev || (dev->header.type != DEV_TYPE_BLOCK)) {
		return (NULL);
	}

	if (diskno >= DISKS_PER_CONTROLLER_MAX) {
		return (NULL);
	}

	snprintf(temp, sizeof(temp), "%sd%1u", dev->header.name, diskno);
	tmp = lookup_name(temp);

	if (tmp) {
		kerrprintf("Disk %s already in list, skipping ...\n", temp);
		return (NULL);
	}

	buffer = diskno;
	bdrv = device_block_driver(dev);
	if (bdrv->cmn.ioctrl_fn(&buffer, BLK_GET_SEC, dev->header.unitno) != EOK) {
		return (NULL);
	}

	tmp = calloc(1, sizeof(*tmp));

	if (!tmp) {
		kerrprintf("Out of memory for disk %s\n", temp);
		return (NULL);
	}
	// Check ioctl to validate disk existance
	memcpy(tmp->dv.header.name, temp, sizeof(tmp->dv.header.name));
	tmp->dv.header.unitno = dev->header.unitno;
	tmp->dv.header.type = dev->header.type;
	tmp->dv.bdev = dev->bdev;
	tmp->dv.bdev.diskno = diskno;

	if (EOK != insert_device(tmp)) {
		kerrprintf("Disk %s failed list insertion\n", temp);
		free(tmp);
		return (NULL);
	}

	kmsgprintf("Created disk %s\n", temp);

	devices_count[DEV_TYPE_BLOCK]++;

	return (&tmp->dv);
}
