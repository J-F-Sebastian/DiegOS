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

#include <unistd.h>
#include <diegos/ioctl.h>
#include <errno.h>

#include "fdescr_private.h"

int ioctl(int fd, unsigned op, void *arg)
{
	struct fd_data *fddata = fdget(fd);
	driver_header_t *drv = NULL;
	device_header_t *devhdr = NULL;

	if (!fddata) {
		errno = EBADF;
		return (-1);
	}

	if (!arg || !(fddata->flags & FD_DATA_IS_INUSE)) {
		errno = EINVAL;
		return (-1);
	}

	drv = device_driver_header(fddata->rawdev);
	devhdr = device_header(fddata->rawdev);
	errno = drv->ioctrl_fn(arg, op, devhdr->unitno);

	return ((errno == EOK) ? 0 : -1);
}
