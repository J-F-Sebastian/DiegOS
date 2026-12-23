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

#include "char_rw_private.h"

int char_read(struct fd_data *fddata, char *buf, size_t *bytes)
{
	int retcode;
	device_t *ptr = fddata->rawdev;
	stream_device_t *sdev = device_as_stream(ptr);
	char_driver_t *cdrv = device_char_driver(ptr);

	if (sdev->read_fn) {
		retcode = sdev->read_fn(buf, bytes, cdrv, ptr->header.unitno);
	} else {
		retcode = cdrv->read_fn(buf, bytes, ptr->header.unitno);
	}

	return retcode;
}

int char_write(struct fd_data *fddata, const char *buf, size_t *bytes)
{
	int retcode;
	device_t *ptr = fddata->rawdev;
	stream_device_t *sdev = device_as_stream(ptr);
	char_driver_t *cdrv = device_char_driver(ptr);

	if (sdev->write_fn) {
		retcode = sdev->write_fn(buf, bytes, cdrv, ptr->header.unitno);
	} else {
		retcode = cdrv->write_fn(buf, bytes, ptr->header.unitno);
	}

	return retcode;
}
