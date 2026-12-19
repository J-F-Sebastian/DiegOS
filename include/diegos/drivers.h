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

#ifndef _DRIVERS_H_
#define _DRIVERS_H_

#include <diegos/poll.h>
#include <diegos/if.h>

/* Definitions MUST STAY HERE */

#define DRV_NAME_LEN        (11)
#define DRV_UNIT_MAX        (4)
#define DRV_MAX_ADDR_LEN    (16)

#include <diegos/drivers_common.h>
#include <diegos/char_drivers.h>
#include <diegos/block_drivers.h>
#include <diegos/net_drivers.h>
#include <diegos/ui_drivers.h>

int driver_def_ok(unsigned unitno);

int driver_def_error(unsigned unitno);

int kdrvprintf(const char *fmt, ...);

#endif
