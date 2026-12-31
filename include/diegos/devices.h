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

#ifndef _DEVICES_H_
#define _DEVICES_H_

#include <types_common.h>
#include <stddef.h>
#include <diegos/drivers.h>

/*
 * Device name length in bytes, excluding terminating NULL
 */
#define DEV_NAME_LEN (15)
/*
 * Default block size (sector size for disks).
 */
#define DEF_BLOCK_SIZE (512)

enum DEVICE_TYPE {
	/*
	 * Device is a character stream device
	 */
	DEV_TYPE_CHAR,
	/*
	 * Device is a block device
	 */
	DEV_TYPE_BLOCK,
	/*
	 * Device is a graphical video card
	 */
	DEV_TYPE_GFX_UI,
	/*
	 * Device is a text video card
	 */
	DEV_TYPE_TXT_UI,
	/*
	 * Maximum device type
	 */
	DEV_TYPE_MAX
};

/*
 * Read and write function prototypes.
 * Declare these and set them into a device by calling device_set_access()
 * to specialize the devices behavior.
 *
 * PARAMETERS IN
 * const void *buf - the source buffer
 * size_t *bytes - pointer to the amount of data in bytes to be transferred to the driver
 * void *drv - a driver instance
 * unsigned unitno - the unit number of the driver
 *
 * PARAMETERS OUT
 * size_t *bytes - pointer to the amount of data in bytes actually transferred to the driver
 *
 * RETURNS
 * EINVAL if buf or drv are NULL
 * Any return code from the driver function call
 */
typedef int (*device_write_fn)(const void *buf, size_t *bytes, void *drv, unsigned unitno);
/*
 * PARAMETERS IN
 * void *buf - the destination buffer
 * size_t *bytes - the amount of data in bytes to be transferred from the driver
 * void *drv - a driver instance
 * unsinged unitno - the unit number of the driver
 *
 * PARAMETERS OUT
 * size_t *bytes - pointer to the amount of data in bytes actually transferred from the driver
 *
 * RETURNS
 * EINVAL if buf or drv are NULL
  * Any return code from the driver function call
 */
typedef int (*device_read_fn)(void *buf, size_t *bytes, void *drv, unsigned unitno);

typedef struct device_header {
	/*
	 * Name of the device, to be filled at creation time.
	 */
	char name[DEV_NAME_LEN + 1];
	/*
	 * The driver's unit number used by this device
	 */
	unsigned unitno;
	/*
	 * Device type, from enum DEVICE_TYPE
	 */
	unsigned type;

} device_header_t;

typedef struct stream_device {

	/*
	 * Pointer to the driver instance
	 */
	union {
		void *drv;
		driver_header_t *cmn;
		char_driver_t *cdrv;
		text_driver_t *tdrv;
		graphics_driver_t *gdrv;
		net_driver_t *ndrv;
	};
	/*
	 * Write function, if set, is invoked in place of raw driver write access
	 */
	device_write_fn write_fn;
	/*
	 * Read function, if set, is invoked in place of raw driver read access
	 */
	device_read_fn read_fn;

} stream_device_t;

typedef struct block_device {

	/*
	 * Pointer to the driver instance
	 */
	union {
		void *drv;
		driver_header_t *cmn;
		block_driver_t *bdrv;
	};
	/*
	 * Disk number
	 */
	uint16_t diskno;

} block_device_t;

typedef struct device {
	/*
	 * Common header
	 */
	device_header_t header;
	union {
		driver_header_t *cmn;
		stream_device_t sdev;
		block_device_t bdev;
	};

} device_t;

static inline stream_device_t *device_as_stream(device_t *dev)
{
	return &dev->sdev;
}

static inline block_device_t *device_as_block(device_t *dev)
{
	return &dev->bdev;
}

static inline device_header_t *device_header(device_t *dev)
{
	return &dev->header;
}

static inline driver_header_t *device_driver_header(device_t *dev)
{
	return dev->cmn;
}

static inline char_driver_t *device_char_driver(device_t *dev)
{
	return dev->sdev.cdrv;
}

static inline text_driver_t *device_text_driver(device_t *dev)
{
	return dev->sdev.tdrv;
}

static inline graphics_driver_t *device_graphics_driver(device_t *dev)
{
	return dev->sdev.gdrv;
}

static inline net_driver_t *device_net_driver(device_t *dev)
{
	return dev->sdev.ndrv;
}

static inline block_driver_t *device_block_driver(device_t *dev)
{
	return dev->bdev.bdrv;
}

/*
 * Called by platform init routines, device_create() return a pointer to
 * the newly created device.
 * Devices are linked in a doubly-linked list.
 *
 * PARAMETERS IN
 * const void *inst - a pointer to a driver interface.
 * unsigned unitno  - the device unit.
 *
 * RETURNS
 * A valid pointer to a new device object in case of success, NULL in any other
 * case.
 */
device_t *device_create(const void *inst, unsigned unitno);

/*
 * Called after device_create(), used to set custom read and write function
 * replacing raw read and write calls to the underlaying driver.
 * The function calls will access the driver for I/O, but will have a chance to
 * modify/work on the data before transferring to/from the driver.
 * This is expecially useful for those devices offering raw data to be elaborated
 * or translated, i.e. input devices (keyboards) or GPS or sensors.
 * A device is properly initialized without these calls, with one of them or with both.
 * If the function calls are NULL in the device they can be set.
 * If the function calls are valorized in the device they can be set to NULL.
 * To update any function call the same must be set to NULL first, then to a proper
 * function pointer value.
 *
 * PARAMETERS IN
 * device_t *dev - a pointer to a device
 * device_write_fn wfn - a pointer to a custom write function or NULL
 * device_read_fn rfn - a pointer to a custom read function or NULL
 *
 * RETURNS
 * EINVAL if dev is NULL or
 *
 *        +-------+-------+-----------------+----------------+
 *        |  wfn  |  rfn  | write fn in dev | read fn in dev |
 *        +-------+-------+-----------------+----------------+
 *        |  ptr1 |  ptr2 |     ptrx        |     ptry       |
 *        +-------+-------+-----------------+----------------+
 *        |  NULL |  ptr2 |     NULL        |     ptry       |
 *        +-------+-------+-----------------+----------------+
 *        |  ptr1 |  NULL |     ptrx        |     NULL       |
 *        +-------+-------+-----------------+----------------+
 *
 *  EOK if
 *
 *        +-------+-------+-----------------+----------------+
 *        |  wfn  |  rfn  | write fn in dev | read fn in dev |
 *        +-------+-------+-----------------+----------------+
 *        |  ptr1 |  ptr2 |     NULL        |     NULL       |
 *        +-------+-------+-----------------+----------------+
 *        |  NULL |  ptr2 |     ptrx        |     NULL       |
 *        +-------+-------+-----------------+----------------+
 *        |  ptr1 |  NULL |     NULL        |     ptry       |
 *        +-------+-------+-----------------+----------------+
 *        |  NULL |  NULL |     ptrx        |     ptry       |
 *        +-------+-------+-----------------+----------------+
 *        |  NULL |  NULL |     NULL        |     NULL       |
 *        +-------+-------+-----------------+----------------+
 */
int device_set_access(device_t * dev, device_write_fn wfn, device_read_fn rfn);

/*
 * device_lookup() retrieves a pointer to a device.
 * The search key is the driver's name and the unit number.
 *
 * PARAMETERS IN
 * const char *drvname - the driver name.
 * unsigned unitno - the device unit.
 *
 * RETURNS
 * A valid pointer to an existing device object in case of success,
 * NULL in any other case.
 */
device_t *device_lookup(const char *drvname, unsigned unitno);

/*
 * device_lookup_name() retrieves a pointer to a device.
 * The search key is the full device's name (name plus unit).
 *
 * PARAMETERS IN
 * const char *devname - the device name.
 *
 * RETURNS
 * A valid pointer to an existing device object in case of success,
 * NULL in any other case.
 */
device_t *device_lookup_name(const char *devname);

/*
 * device_get_first() retrieves a pointer to the first device in list.
 *
 * PARAMETERS IN/OUT
 * uint64_t *search - the browse context, initialized by the callee.
 *                    Caller must not modify the structure and does not need
 *                    to initialize it.
 *
 * RETURNS
 * A valid pointer to an existing device object in case of success,
 * NULL in any other case.
 */
device_t *device_get_first(uint64_t * search);

/*
 * device_get_first_of_type() retrieves a pointer to the first device in list
 * of the specified type.
 *
 * PARAMETERS IN/OUT
 * uint64_t *search - the browse context, initialized by the callee.
 *                    Caller must not modify the structure and does not need
 *                    to initialize it.
 *
 * PARAMETERS IN
 * unsigned type - the device type to search for, from enum DEVICE_TYPE.
 *                 DEV_TYPE_MAX is a valid value, in this case the first device of any type is returned.
 *
 * RETURNS
 * A valid pointer to an existing device object in case of success,
 * NULL in any other case.
 */
device_t *device_get_first_of_type(uint64_t * search, unsigned type);

/*
 * device_get_next() retrieves a pointer to the device next to the one passed in parameter search.
 * If a device type is specified in the search structure, only devices of that type will be returned.
 *
 * PARAMETERS IN
 * uint64_t *search - the browse context, initialized by device_get_first() or device_get_first_of_type().
 *
 * RETURNS
 * A valid pointer to an existing device object in case of success,
 * NULL in any other case.
 */
device_t *device_get_next(uint64_t * search);

/*
 * device_get_count() returns the number of devices of the specified type.
 *
 * PARAMETERS IN
 * unsigned type - the device type to count, from enum DEVICE_TYPE.
 * 	           DEV_TYPE_MAX is a valid value, in this case the total number of devices is returned.
 *
 * RETURNS
 * The number of devices of the specified type.
 */
unsigned device_get_count(unsigned type);

#endif
