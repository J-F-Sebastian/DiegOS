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

#include <libs/list.h>
#include <stdio.h>
#include <assert.h>
#include <diegos/kernel.h>
#include <diegos/devices.h>
#include <fs/fs.h>
#include <unistd.h>

#include "fs_core.h"

static const char *disks[] = {
	"/dev/fd0d0",
	"/dev/fd0d1",
	"/dev/hd0",
	"/dev/hd1",
	"/dev/hd2",
	"/dev/hd3",
	"/dev/hd4",
	"/dev/hd5",
	"/dev/hd6",
	"/dev/hd7",
	"/dev/hd8",
	"/dev/hd9",
	"/dev/hd10",
	"/dev/hd11",
	"/dev/hd12",
	"/dev/hd13"
};

static void fs_core_main_entry(void)
{
	unsigned i = 0;

	sleep(5);

	/*
	 * Now loop and scan block devices for partitions.
	 * Keep only running devices.
	 */
	while (i < NELEMENTS(disks)) {
		printf("Scanning block device %s for partitions...\n", disks[i]);
		fs_search_for_partitions(disks[i]);
		i++;
	}

	//test();
	fs_mount_all_partitions();

	while (TRUE) {
		// thread_suspend();
		sleep(1);
	}
}

void filesystem_run()
{
	uint8_t pid;
	BOOL retcode;

	retcode = thread_create("fs", THREAD_PRIO_NORMAL, fs_core_main_entry, 0, 16 * 1024, &pid);

	assert(TRUE == retcode);
}
