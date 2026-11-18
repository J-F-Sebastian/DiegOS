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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fs/partition.h>

int partition_name2cdp(const char *partname, partition_cdp_t *cdp)
{
	size_t len;

	if (!partname || !cdp)
		return (EINVAL);

	if (strlen(partname) > PART_NAME_LEN)
		return (ENAMETOOLONG);

	len = strcspn(partname, "/");
	if (!len)
		return (ESYNTAX);
	if (len > 11)
		return (ENAMETOOLONG);

	snprintf(cdp->controller, len + 1, "%s", partname);

	/*
	 * The syntax after the controller name is defitively
	 * positional, so instead of calling strcspn again
	 * we can simply check that all characters are in the right
	 * place!
	 */

	partname += len + 1;
	if ((partname[0] == 'd') && (isdigit(partname[1])) && (partname[2] == '/')
	    && (partname[3] == 'p') && (isdigit(partname[4]))) {

		cdp->disk = atoi(partname + 1);
		cdp->partition = atoi(partname + 4);
		return (EOK);
	}

	return (ESYNTAX);
}

int partition_cdp2name(const partition_cdp_t *cdp, char *partname)
{
	if (!partname || !cdp)
		return (EINVAL);

	snprintf(partname, PART_NAME_LEN + 1, "%.11s/d%.1u/p%.1u",
		 cdp->controller, cdp->disk, cdp->partition);

	return (EOK);
}
