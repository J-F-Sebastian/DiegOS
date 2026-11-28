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
#include <errno.h>
#include <diegos/devices.h>

#include "disk_access.h"

/*
 * This implementation of the disk_access API supports DiegOS block devices
 */

struct my_context {
	struct disk_geometry geom;
	device_t *disk;
};

int disk_init(const char *dev, void **ctx)
{
	device_t *disk = 0;
	size_t len;
	char devname[DEV_NAME_LEN + 1] = { 0 };
	struct disk_geometry geom;
	struct my_context *context;

	len = strcspn(dev, "/");

	if (!dev || !ctx || !len || (len > DEV_NAME_LEN))
		return (EINVAL);

	memset(devname, 0, sizeof(devname));
	strncpy(devname, dev, len);

	*ctx = NULL;
	disk = device_lookup_name(devname);
	if (!disk) {
		return (ENODEV);
	}

	if (disk->header.type != DEV_TYPE_BLOCK)
		return (EPERM);

	geom.bytes_per_sector = disk->bdrv->block_size;
	geom.num_of_sectors = disk->bdrv->block_count;

	context = malloc(sizeof(*context));
	if (!context) {
		return (ENOMEM);
	}

	context->disk = disk;
	context->geom = geom;
	*ctx = context;

	return (EOK);
}

int disk_done(void *ctx)
{
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx)
		return (EINVAL);

	memset(mctx, 0, sizeof(*mctx));
	free(mctx);

	return (EOK);
}

int disk_get_geometry(void *ctx, struct disk_geometry *geom)
{
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx || !geom) {
		return (EINVAL);
	}

	*geom = mctx->geom;

	return (EOK);
}

int disk_read(void *ctx, unsigned sec, unsigned numsec, char *buf)
{
	int status;
	int retcode;
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx ||
	    !numsec ||
	    !buf ||
	    (sec > mctx->geom.num_of_sectors) ||
	    (numsec > mctx->geom.num_of_sectors) || ((sec + numsec) > mctx->geom.num_of_sectors)) {
		return (EINVAL);
	}

	status = device_io_rq_lock(mctx->disk);
	if (status != EOK) {
		return (status);
	}

	status =
	    device_io_rq_add_read(mctx->disk, buf, numsec * mctx->geom.bytes_per_sector, sec, 0);

	if (status != EOK) {
		device_io_rq_abort(mctx->disk);
		device_io_rq_unlock(mctx->disk);
		return (status);
	}

	status = device_io_rq_commit(mctx->disk, &retcode);
	device_io_rq_unlock(mctx->disk);

	if (status != EOK || retcode != EOK) {
		return (status == EOK) ? (retcode) : (status);
	}

	return (EOK);
}

int disk_write(void *ctx, unsigned sec, unsigned numsec, const char *buf)
{
	int status;
	int retcode;
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx ||
	    !numsec ||
	    !buf ||
	    (sec > mctx->geom.num_of_sectors) ||
	    (numsec > mctx->geom.num_of_sectors) || ((sec + numsec) > mctx->geom.num_of_sectors)) {
		return (EINVAL);
	}

	status = device_io_rq_lock(mctx->disk);
	if (status != EOK) {
		return (status);
	}

	status =
	    device_io_rq_add_write(mctx->disk, buf, numsec * mctx->geom.bytes_per_sector, sec, 0);

	if (status != EOK) {
		device_io_rq_abort(mctx->disk);
		device_io_rq_unlock(mctx->disk);
		return (status);
	}

	status = device_io_rq_commit(mctx->disk, &retcode);
	device_io_rq_unlock(mctx->disk);

	if (status != EOK || retcode != EOK) {
		return (status == EOK) ? (retcode) : (status);
	}

	return (EOK);
}
