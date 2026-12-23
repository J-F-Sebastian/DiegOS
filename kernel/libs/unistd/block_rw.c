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

#include <errno.h>
#include "block_rw_private.h"

int block_read(struct fd_data *fddata, char *buf, size_t blks)
{
	device_t *ptr = fddata->rawdev;
	block_driver_t *bdrv = device_block_driver(ptr);
	block_request_t req;

	req.start_block = fddata->rawdev_blockpos;
	req.block_count = blks;
	req.buffer = (void *)buf;
	req.cmd = 0;		/* READ */
	req.errors = 0;
	req.disk = fddata->diskno;

	return (bdrv->read_fn(&req, device_header(ptr)->unitno));
}

int block_write(struct fd_data *fddata, const char *buf, size_t blks)
{
	device_t *ptr = fddata->rawdev;
	block_driver_t *bdrv = device_block_driver(ptr);
	block_request_t req;

	req.start_block = fddata->rawdev_blockpos;
	req.block_count = blks;
	req.buffer = (void *)buf;
	req.cmd = 1;		/* WRITE */
	req.errors = 0;
	req.disk = fddata->diskno;

	return (bdrv->write_fn(&req, device_header(ptr)->unitno));
}
