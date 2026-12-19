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
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "block_rw_private.h"
#include "char_rw_private.h"

ssize_t write(int fd, const void *buf, size_t n)
{
	struct fd_data *fddata = fdget(fd);
	const char *wbuf = (const char *)buf;
	int retcode;
	uint32_t check;
	ssize_t retn = 0;

	if (!fddata) {
		errno = EBADF;
		return (-1);
	}

	if (!buf || !(fddata->flags & FD_DATA_IS_INUSE)) {
		errno = EINVAL;
		return (-1);
	}

	if (fddata->flags & FD_DATA_IS_RAW) {

		switch (fddata->rawdev->header.type) {

		case DEV_TYPE_CHAR:
			retcode = char_write(fddata, (char *)buf, &n);
			errno = retcode;
			return ((n) ? (ssize_t) n : (-1));

		case DEV_TYPE_BLOCK:
			/*
			 * check is the maximum amount of bytes that can be written
			 * from the device starting from the current position.
			 */
			check = (fddata->rawdev_blockcount - fddata->rawdev_blockpos);
			check *= fddata->rawdev_blocksize;
			check -= fddata->rawdev_blockoffset;

			if (check < n) {
				errno = EOVERFLOW;
				return (-1);
			}

			if (fddata->rawdev_blockoffset) {
				retcode = block_read(fddata, fddata->rawdev_blockbuf, 1);
				if (retcode) {
					errno = retcode;
					return (-1);
				}
				retn = fddata->rawdev_blocksize - fddata->rawdev_blockoffset;
				memcpy(fddata->rawdev_blockbuf + fddata->rawdev_blockoffset, wbuf,
				       retn);
				retcode = block_write(fddata, fddata->rawdev_blockbuf, 1);
				if (retcode) {
					errno = retcode;
					return (-1);
				}
				n -= retn;
				wbuf += retn;
				++fddata->rawdev_blockpos;
				fddata->rawdev_blockoffset = 0;
			}

			retcode = block_write(fddata, wbuf, n / fddata->rawdev_blocksize);

			if (retcode) {
				errno = retcode;
				return (retn);
			}

			wbuf += (n / fddata->rawdev_blocksize) * fddata->rawdev_blocksize;
			fddata->rawdev_blockpos += n / fddata->rawdev_blocksize;
			retn += (n / fddata->rawdev_blocksize) * fddata->rawdev_blocksize;

			n = n % fddata->rawdev_blocksize;
			if (n) {
				retcode = block_read(fddata, fddata->rawdev_blockbuf, 1);
				if (retcode) {
					errno = retcode;
					return (-1);
				}
				memcpy(fddata->rawdev_blockbuf, wbuf, n);
				retcode = block_write(fddata, fddata->rawdev_blockbuf, 1);
				if (retcode) {
					errno = retcode;
					return (-1);
				}
				fddata->rawdev_blockoffset = n;
				retn += n;
			}
			return ((ssize_t) retn);

		}
	}

	errno = ENOSYS;
	return (-1);
}
