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

#ifndef _DEVICES_PRIVATE_H_
#define _DEVICES_PRIVATE_H_

/*
 * Initialize the devices library.
 * Must be called internally by the kernel init routine.
 *
 * RETURN VALUES
 * TRUE if initialization succeeded,
 * FALSE in any other case.
 */
BOOL init_devices_lib(void);

/*
 * Start all registered devices.
 * Each supported device start function is invoked once.
 *
 * RETURN VALUES
 * none
 */
void start_devices_lib(void);

#endif				// _DEVICES_PRIVATE_H_
