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

	if (ptr->header.read_fn) {
		retcode = ptr->header.read_fn(buf, bytes, ptr->cdrv, ptr->header.unitno);
	} else {
		retcode = ptr->cdrv->read_fn(buf, bytes, ptr->header.unitno);
	}

	return retcode;
}

int char_write(struct fd_data *fddata, const char *buf, size_t *bytes)
{
	int retcode;
	device_t *ptr = fddata->rawdev;

	if (ptr->header.write_fn) {
		retcode = ptr->header.write_fn(buf, bytes, ptr->cdrv, ptr->header.unitno);
	} else {
		retcode = ptr->cdrv->write_fn(buf, bytes, ptr->header.unitno);
	}

	return retcode;
}
