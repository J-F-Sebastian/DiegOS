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

#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "fdescr_private.h"

int close(int fd)
{
	struct fd_data *fddata = fdget(fd);

	if (!fddata) {
		errno = EBADF;
		return (EBADF);
	}

	if (!(fddata->flags & FD_DATA_IS_INUSE)) {
                errno = EBADF;
                return (EBADF);
        }

        if (fddata->absfname) {
                free(fddata->absfname);
                fddata->absfname = NULL;
        }

        fddata->flags = 0;
        fddata->rawdev->cmn->stop_fn(fddata->rawdev->header.unitno);
        fddata->rawdev = NULL;
        fddata->rawdev_blocksize = 0;
        fddata->rawdev_blockcount = 0;
        fddata->rawdev_blockpos = 0;
        fddata->rawdev_blockoffset = 0;
        free(fddata->rawdev_blockbuf);
        fddata->rawdev_blockbuf = NULL;

        errno = EOK;
        return (EOK);
}