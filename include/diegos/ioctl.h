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

#ifndef _IOCTL_H_
#define _IOCTL_H_

#define IOCTL_NRBITS	8
#define IOCTL_TYPEBITS	8
#define IOCTL_SIZEBITS	8
#define IOCTL_DIRBITS	2

#define IOCTL_NRMASK	((1 << IOCTL_NRBITS)-1)
#define IOCTL_TYPEMASK	((1 << IOCTL_TYPEBITS)-1)
#define IOCTL_SIZEMASK	((1 << IOCTL_SIZEBITS)-1)
#define IOCTL_DIRMASK	((1 << IOCTL_DIRBITS)-1)

#define IOCTL_NRSHIFT	0
#define IOCTL_TYPESHIFT	(IOCTL_NRSHIFT+IOCTL_NRBITS)
#define IOCTL_SIZESHIFT	(IOCTL_TYPESHIFT+IOCTL_TYPEBITS)
#define IOCTL_DIRSHIFT	(IOCTL_SIZESHIFT+IOCTL_SIZEBITS)

/*
 * Direction bits.
 */
#define IOCTL_DIR_NONE	0U
/* from caller to device/driver */
#define IOCTL_DIR_WRITE	1U
/* from device/driver to caller */
#define IOCTL_DIR_READ	2U
/* both from caller to device/driver and from device/driver to caller */
#define IOCTL_DIR_RW	3U

#define IOCTL_IOC(dir,type,nr,size) \
	(((dir)  << IOCTL_DIRSHIFT) | \
	 ((type) << IOCTL_TYPESHIFT) | \
	 ((nr)   << IOCTL_NRSHIFT) | \
	 ((size) << IOCTL_SIZESHIFT))

/*
 * Used to declare enumerates for ioctl for drivers.
 * The type is usually a character, the nr is a sequential number.
 * The size is the size of the buffer passed as parameter to the ioctl (in 32 bits words).
 * The direction is the direction of the data transfer, if any.
 * The direction is optional, if not specified it defaults to NONE.
 */
#define IOCTL_IO(type,nr)	 IOCTL_IOC(IOCTL_DIR_NONE,(type),(nr),0)
#define IOCTL_IOR(type,nr,size)	 IOCTL_IOC(IOCTL_DIR_READ,(type),(nr),sizeof(size))
#define IOCTL_IOW(type,nr,size)	 IOCTL_IOC(IOCTL_DIR_WRITE,(type),(nr),sizeof(size))
#define IOCTL_IOWR(type,nr,size) IOCTL_IOC(IOCTL_DIR_RW,(type),(nr),sizeof(size))

/* used to decode ioctl numbers.. */
#define IOCTL_DIR(nr)		(((nr) >> IOCTL_DIRSHIFT) & IOCTL_DIRMASK)
#define IOCTL_TYPE(nr)		(((nr) >> IOCTL_TYPESHIFT) & IOCTL_TYPEMASK)
#define IOCTL_NR(nr)		(((nr) >> IOCTL_NRSHIFT) & IOCTL_NRMASK)
#define IOCTL_SIZE(nr)		(((nr) >> IOCTL_SIZESHIFT) & IOCTL_SIZEMASK)

int ioctl(int fd, unsigned op, void *arg);

#endif