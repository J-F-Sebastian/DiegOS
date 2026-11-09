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

#define DEV_NAME_LEN (15)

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
	/*
	 * Write function, if set, is invoked in place of raw driver write access
	 */
	device_write_fn write_fn;
	/*
	 * Read function, if set, is invoked in place of raw driver read access
	 */
	device_read_fn read_fn;

} device_header_t;

typedef struct device {
	device_header_t header;
	union {
		void *drv;
		driver_header_t *cmn;
		char_driver_t *cdrv;
		block_driver_t *bdrv;
		text_driver_t *tdrv;
		grafics_driver_t *gdrv;
		net_driver_t *ndrv;
	};
} device_t;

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

/*
 * Perform writing to devices. If the driver support suspending (blocking)
 * write operations and the driver is busy, the thread will suspend and
 * wait for completion.
 * If the device is busy EAGAIN error code is returned.
 * This function fails if invoked for a block device.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * char *buf     - the data buffer to be transmitted by the device
 * size_t bytes  - the size of the data buffer
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * EAGAIN if the device is busy transmitting data
 * EIO if the driver failed to complete the write operation
 * EPERM if the device is not a character stream device
 * A value greater than or equal to 0 in case of successful transmission, the
 * returned value is the amount of bytes transmitted (it might not match the
 * value passed in with the parameter bytes).
 */
int device_io_tx(device_t * dev, const char *buf, size_t *bytes);

/*
 * Perform reading from devices. If the driver support suspending (blocking)
 * read operations and the driver is busy or has no data to read, the thread
 * will suspend and wait for completion.
 * If the device is busy EAGAIN error code is returned.
 * This function fails if invoked for a block device.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * char *buf     - the data buffer to store data read from the device
 * size_t bytes  - the size of the data buffer
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * EAGAIN if the device is busy reading data
 * EIO if the driver failed to complete the read operation
 * EPERM if the device is not a character stream device
 * A value greater than or equal to 0 in case of successful read, the
 * returned value is the amount of bytes read in the buffer (it might not match
 * the value passed in with the parameter bytes).
 */
int device_io_rx(device_t * dev, char *buf, size_t *bytes);

/*
 * Perform locking of the device's request queue.
 * If the device is not a block device or the request
 * queue mutex is already locked, an error code is returned.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * EBUSY if the device is already locked by the calling thread
 * ENOTBLK if the device is not a block device
 * EOK if the device's request queue mutex is successfully locked
 */
int device_io_rq_lock(device_t * dev);

/*
 * Perform unlocking of the device's request queue.
 * If the device is not a block device or the request
 * queue mutex is not locked, an error code is returned.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * EPERM if the device is not locked by the calling thread
 * ENOTBLK if the device is not a block device
 * EOK if the device's request queue mutex is successfully unlocked
 */
int device_io_rq_unlock(device_t * dev);

/*
 * Perform I/O on the device's request queue for reading.
 * If the device is not a block device or the request queue is not locked,
 * an error code is returned.
 * Parameters are copied into the request queue and stacked for later commit.
 * Data pointed to by buf must remain valid until the request queue is committed.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * char *buf     - the data buffer to store data read from the device
 * size_t bytes  - the size of the data buffer
 * uint64_t sblock - the block number to start the operation at
 * unsigned dsk - the disk number
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is full
 * EBUSY if the device's request queue is not empty and the last request is not a read operation
 * EOK if the operation is successful
 */
int device_io_rq_add_read(device_t * dev, char *buf, size_t bytes, uint64_t sblock,
			  unsigned dsk);

/*
 * Perform I/O on the device's request queue for writing.
 * If the device is not a block device or the request queue is not locked,
 * an error code is returned.
 * Parameters are copied into the request queue and stacked for later commit.
 * Data pointed to by buf must remain valid until the request queue is committed.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * const char *buf - the data buffer to be transmitted by the device
 * size_t bytes  - the size of the data buffer
 * uint64_t sblock - the block number to start the operation at
 * unsigned dsk - the disk number
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is full
 * EBUSY if the device's request queue is not empty and the last request is not a write operation
 * EOK if the operation is successful
 */
int device_io_rq_add_write(device_t * dev, const char *buf, size_t bytes, uint64_t sblock,
			   unsigned dsk);

/*
 * Commit the device's request queue for execution.
 * The operation is performed atomically keeping the lock on the device.
 * Reads and writes are performed in homogeneous sets, i.e. consecutive reads
 * are performed as a whole, then consecutive writes are performed as a whole.
 * The process is repeated until all reads and writes are completed.
 * Status of each operation is reported in retcodes.
 * In case of failure the function will also report an error code for every
 * operation in the queue.
 * An error value of EAGAIN in retcodes means the operation should be repeated
 * as it was not performed.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 *
 * PARAMETERS OUT
 * int *retcodes - pointer to an array of return codes
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is empty
 * EIO if the driver failed to complete the write operation
 * EOK if the operation is successful
 */
int device_io_rq_commit(device_t * dev, int *retcodes);

/*
 * Abort all operations in the device's request queue.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is empty
 * EIO if the driver failed to complete the write operation
 * EOK if the operation is successful
 */
int device_io_rq_abort(device_t * dev);

/*
 * Perform one I/O write on the device.
 * The function locks the queue, commit the write, and unlocks the queue.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * char *buf     - the data buffer to store data read from the device
 * size_t bytes  - the size of the data buffer
 * uint64_t sblock - the block number to start the operation at
 * unsigned dsk - the disk number
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is full
 * EBUSY if the device's request queue is not empty and the last request is not a read operation
 * EOK if the operation is successful
 */
int device_io_rq_single_write(device_t * dev, const char *buf, size_t bytes, uint64_t sblock,
			      unsigned dsk);

/*
 * Perform one I/O read on the device.
 * The function locks the queue, commit the read, and unlocks the queue.
 *
 * PARAMETERS IN
 * device_t *dev - the device performing I/O
 * char *buf     - the data buffer to store data read from the device
 * size_t bytes  - the size of the data buffer
 * uint64_t sblock - the block number to start the operation at
 * unsigned dsk - the disk number
 *
 * RETURNS
 * EINVAL if parameters are not valid
 * ENOTBLK if the device is not a block device
 * EPERM if the device's request queue mutex is not locked
 * EAGAIN if the device's request queue is full
 * EBUSY if the device's request queue is not empty and the last request is not a read operation
 * EOK if the operation is successful
 */
int device_io_rq_single_read(device_t * dev, char *buf, size_t bytes, uint64_t sblock,
			     unsigned dsk);

/*
 * Perform polling. If the driver support polling the corresponding
 * function is invoked and the reported events stored into events paramenter.
 *
 * PARAMETERS IN
 * device_t *dev - the device we are performing the poll on
 * poll_table_t *table - the poll table, an internal structure managed by the poll APO
 *
 * PARAMETERS OUT
 * short *events - the events reported by the underlying driver poll call.
 *
 * RETURNS
 * EINVAL if dev or events are NULL
 * EOK in case of success
 */
int device_poll(device_t * dev, poll_table_t * table, short *events);

#endif
