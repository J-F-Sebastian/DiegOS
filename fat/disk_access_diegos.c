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
#include <unistd.h>
#include <fcntl.h>
#include <diegos/ioctl.h>
#include <diegos/ioctls/blk_ioctl.h>
#include <fs/partition.h>

#include "disk_access.h"

/*
 * This implementation of the disk_access API supports DiegOS block devices
 */

struct my_context {
	struct disk_geometry geom;
	int disk;
};

int disk_init(const char *dev, void **ctx)
{
	int disk = 0;
	char devname[64] = { 0 };
	struct disk_geometry geom;
	struct my_context *context;
	partition_cdp_t cdp;
	unsigned data;

	if (!dev || !ctx)
		return (EINVAL);

	if (partition_name2cdp(dev, &cdp) != EOK) {
		return (EINVAL);
	}

	memset(devname, 0, sizeof(devname));
	snprintf(devname, sizeof(devname), "/dev/%.11sd%1u", cdp.controller, cdp.disk);

	*ctx = NULL;
	disk = open(devname, O_RDWR, 0);
	if (disk < 0) {
		return (ENODEV);
	}

	data = cdp.disk;
	if (ioctl(disk, BLK_GET_LBA, &data) != EOK) {
		close(disk);
		return (EIO);
	}
	geom.num_of_sectors = data;

	data = cdp.disk;
	if (ioctl(disk, BLK_GET_SEC, &data) != EOK) {
		close(disk);
		return (EIO);
	}
	geom.bytes_per_sector = data;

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

	close(mctx->disk);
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
	ssize_t retcode;
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx ||
	    !numsec ||
	    !buf ||
	    (sec > mctx->geom.num_of_sectors) ||
	    (numsec > mctx->geom.num_of_sectors) || ((sec + numsec) > mctx->geom.num_of_sectors)) {
		return (EINVAL);
	}

	lseek(mctx->disk, sec * mctx->geom.bytes_per_sector, SEEK_SET);
	retcode = read(mctx->disk, buf, numsec * mctx->geom.bytes_per_sector);
	if (retcode < 0) {
		return (EIO);
	}
	if (retcode != (ssize_t) (numsec * mctx->geom.bytes_per_sector)) {
		return (EIO);
	}

	return (EOK);
}

int disk_write(void *ctx, unsigned sec, unsigned numsec, const char *buf)
{
	ssize_t retcode;
	struct my_context *mctx = (struct my_context *)ctx;

	if (!mctx ||
	    !numsec ||
	    !buf ||
	    (sec > mctx->geom.num_of_sectors) ||
	    (numsec > mctx->geom.num_of_sectors) || ((sec + numsec) > mctx->geom.num_of_sectors)) {
		return (EINVAL);
	}

	lseek(mctx->disk, sec * mctx->geom.bytes_per_sector, SEEK_SET);
	retcode = write(mctx->disk, buf, numsec * mctx->geom.bytes_per_sector);
	if (retcode < 0) {
		return (EIO);
	}
	if (retcode != (ssize_t) (numsec * mctx->geom.bytes_per_sector)) {
		return (EIO);
	}

	return (EOK);
}
