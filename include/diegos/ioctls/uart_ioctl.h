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

#ifndef _UART_IOCTL_H_
#define _UART_IOCTL_H_

#include <diegos/ioctl.h>

#define DEV_UART "uart"

enum uart_ioctrl {
	/* Set uart speed in bits per second; 1 unsigned as parameter */
	UART_SET_SPEED = IOCTL_IOW('u', 1, 1),
	/* set uart flow control, see uart docs for values */
	UART_SET_FLOW_CTRL = IOCTL_IOW('u', 2, 1),
	/* set uart bit format, see uart docs for values */
	UART_SET_BITS = IOCTL_IOW('u', 3, 1)
};

#endif
