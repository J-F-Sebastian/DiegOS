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

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <diegos/drivers_ioctl.h>
#include "fdescr_private.h"

#define DEV_PATH "/dev"

int open(const char *filename, int flags, int perms)
{
	unsigned fd, flg;
	struct fd_data *fddata = fdget(0);
	device_t *ptr = NULL;
	driver_header_t *cmn = NULL;

	if (!filename) {
		errno = EINVAL;
		return (EINVAL);
	}

	/*
	 * Only devices right now!
	 */
	if (strncmp(filename, DEV_PATH, sizeof(DEV_PATH) - 1)) {
		errno = EACCES;
		return (EACCES);
	}

	/*
	 * To be added: exclusive access, multiple same-name opens
	 */

	for (fddata = fdget(0), fd = 0; fddata; fddata++, fd++) {
		if ((fddata->flags & FD_DATA_IS_INUSE) == 0) {
			break;
		}
	}

	if (!fddata) {
		errno = ENFILE;
		return (ENFILE);
	}

	memset(fddata, 0, sizeof(struct fd_data));

	switch (flags & 0xFF) {
	case O_WRONLY:
		flg = FD_DATA_IS_W;
		break;
	case O_RDONLY:
		flg = FD_DATA_IS_R;
		break;
	case O_RDWR:
		flg = (FD_DATA_IS_W | FD_DATA_IS_R);
		break;
	default:
		errno = EINVAL;
		return (EINVAL);
	}

	if (flags & O_CREAT) {
		errno = EACCES;
		return (EACCES);
	}

	fddata->rawdev = device_lookup_name(filename + sizeof(DEV_PATH));

	if (!fddata->rawdev) {
		fddata->absfname = NULL;
		errno = ENXIO;
		return (ENXIO);
	}

	ptr = fddata->rawdev;
	flg |= FD_DATA_IS_RAW;

	if (ptr->header.type == DEV_TYPE_BLOCK) {

		fddata->diskno = device_as_block(ptr)->diskno;
		fddata->rawdev_blockcount = fddata->diskno;
		fddata->rawdev_blocksize = fddata->diskno;

		cmn = device_driver_header(fddata->rawdev);
		if (cmn && cmn->start_fn) {
			if (EOK != cmn->start_fn(device_header(fddata->rawdev)->unitno)) {
				return (ENXIO);
			}
		}

		if (EOK !=
		    cmn->ioctrl_fn(&fddata->rawdev_blockcount, BLK_GET_LBA, ptr->header.unitno)) {
			fddata->rawdev_blockcount = 0;
			errno = ENXIO;
			return (ENXIO);
		}

		if (EOK !=
		    cmn->ioctrl_fn(&fddata->rawdev_blocksize, BLK_GET_SEC, ptr->header.unitno)) {
			fddata->rawdev_blockcount = 0;
			fddata->rawdev_blocksize = 0;
			errno = ENXIO;
			return (ENXIO);
		}

		fddata->rawdev_blockbuf = malloc(fddata->rawdev_blocksize);
		if (!fddata->rawdev_blockbuf) {
			fddata->rawdev_blockcount = 0;
			fddata->rawdev_blocksize = 0;
			errno = ENOMEM;
			return (ENOMEM);
		}

	}

	fddata->absfname = calloc(1, strlen(filename));
	if (!fddata->absfname) {
		if (fddata->rawdev_blockbuf) {
			free(fddata->rawdev_blockbuf);
			fddata->rawdev_blockbuf = NULL;
		}
		errno = ENOMEM;
		return (ENOMEM);
	}

	strcpy(fddata->absfname, filename);

	fddata->flags = flg;
	fddata->flags |= FD_DATA_IS_INUSE;

	return (fd);
}
