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

#include <unistd.h>
#include <errno.h>
#include "fdescr_private.h"

off_t lseek(int fd, off_t offset, int whence)
{
	struct fd_data *fddata = fdget(fd);
	if (!fddata) {
		errno = EBADF;
		return ((off_t) - 1);
	}

	if (!(fddata->flags & FD_DATA_IS_INUSE)) {
		errno = EBADF;
		return ((off_t) - 1);
	}

	if (fddata->flags & FD_DATA_IS_RAW) {
		if (fddata->rawdev->header.type != DEV_TYPE_BLOCK) {
			/*
			 * No FS implementation right now!
			 */
			errno = ENOSYS;
			return ((off_t) - 1);
		}
	}

	if ((whence != SEEK_SET) && (whence != SEEK_CUR) && (whence != SEEK_END)) {
		errno = EINVAL;
		return ((off_t) - 1);
	}

	switch (whence) {
	case SEEK_SET:
		if (offset < 0) {
			errno = EINVAL;
			return ((off_t) - 1);
		}
		if ((offset / fddata->rawdev_blocksize) >= fddata->rawdev_blockcount) {
			errno = EINVAL;
			return ((off_t) - 1);
		}
		fddata->rawdev_blockpos = (offset / fddata->rawdev_blocksize);
		fddata->rawdev_blockoffset = (offset % fddata->rawdev_blocksize);
		break;
	case SEEK_CUR:
		if ((offset < 0)
		    && ((fddata->rawdev_blockpos == 0)
			&& (fddata->rawdev_blockoffset + offset < 0))) {
			errno = EINVAL;
			return ((off_t) - 1);
		}
		fddata->rawdev_blockpos +=
		    ((fddata->rawdev_blockoffset + offset) / fddata->rawdev_blocksize);
		fddata->rawdev_blockoffset =
		    ((fddata->rawdev_blockoffset + offset) % fddata->rawdev_blocksize);
		break;
	case SEEK_END:
		if (offset > 0) {
			errno = EINVAL;
			return ((off_t) - 1);
		}
		fddata->rawdev_blockpos =
		    ((fddata->rawdev_blocksize * fddata->rawdev_blockcount + offset -
		      1) / fddata->rawdev_blocksize);
		fddata->rawdev_blockoffset =
		    ((fddata->rawdev_blocksize * fddata->rawdev_blockcount + offset -
		      1) % fddata->rawdev_blocksize);
		break;
	default:
		errno = EINVAL;
		return ((off_t) - 1);
	}

	/*
	 * No FS implementation right now!
	 */
	return ((off_t) - 1);
}
