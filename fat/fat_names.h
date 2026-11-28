/*
 * FAT File System
 *
 * Copyright (C) 2019 Diego Gallizioli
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

#ifndef FAT_NAMES_H
#define FAT_NAMES_H

/*
 * File names are case insensitive, and they are stored in upper case in the directory entry.
 * Any name or string coming from user space (public API) must be converted to upper case
 * before being stored in the directory entry or being compared to a name in the directory entry.
 */
#include <stddef.h>

struct FAT_split_directory {
	char *splits;
	size_t numsplits;
};

/**
 * @brief FAT_parse_directory parse a standard path string and split it in chunks, returning
 * the split directory names in split_dir->splits and the number of splits in split_dir->numsplits.
 * The returned string is null on failure.
 * The caller is responsible for releasing the memory allocated to split_dir->splits, if the return value is 0.
 * splitdir->splits is a contiguous buffer of split_dir->numsplits * DIR_NAMELEN bytes, where each split name
 * is stored in a DIR_NAMELEN byte chunk.
 * splits data area looks like this
 *
 * < - - - - - - DIR_NAMELEN - - - - - - - >
 * +---------------------------------------+
 * +         N A M E 1                     +
 * +         N A M E 2                     +
 * +         N A M E 3                     +
 * +         .........                     +
 * +         .........                     +
 * +         .........                     +
 * +---------------------------------------+
 *
 * The input string is NULL terminated, the directory names ARE NOT NULL terminated as they are
 * FAT names.
 *
 * PARAMETERS IN
 * @param directory a string representing a path name
 * @param dirlen length of the string pointed by directory
 *
 * PARAMETERS OUT
 * @param split_dir pointer to the structure containing the split directory names and their count
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid
 * @return ENOMEM if it was not possible to alloc memory
 * @return ENAMETOOLONG if the parsed directory name exceeds DIR_NAMELEN
 * @return EILSEQ if the parsed directory name contains invalid characters
 */
int FAT_parse_directory(const char *directory, size_t dirlen,
			struct FAT_split_directory *split_dir);

/**
 * @brief FAT_parse_directory_last parse a standard path string and returns the position
 * of the last container, i.e. the last directory containing the final file or directory.
 * The returned position is that of the '\\' folder separator.
 *
 * PARAMETERS IN
 * @param directory a string representing a path name
 * @param dirlen length of the string pointed by directory
 *
 * RETURNS
 * @return the ending position of the last containing folder of the pathname
 * @return 0 if directory is null, dirlen is zero, or no separator is found
 */
size_t FAT_parse_directory_last(const char *directory, size_t dirlen);

/**
 * @brief FAT_build_DIR_name converts a file name or directory name to a FAT name.
 * Name is converted to upper case. The returned string is null on failure.
 *
 * PARAMETERS IN
 * @param name directory entry to be converted
 * @param len length of the string pinted by name
 *
 * PARAMETERS OUT
 * @param output buffer storing the result, null string "" on failure
 *
 * @return EOK on success
 * @return EINVAL if name or output is null
 * @return ENAMETOOLONG if the parsed directory name exceeds DIR_NAMELEN
 * @return EILSEQ if the parsed directory name contains invalid characters
 */
int FAT_build_DIR_name(const char *name, size_t len, char *output);

/**
 * @brief FAT_make_path_relative converts a directory name to a relative path
 * with respect to a given directory.
 * The returned string is null on failure, or if the path cannot be made relative to relto.
 *
 * PARAMETERS IN
 * @param directory directory entry
 * @param relto reference directory for relative path calculation
 *
 * PARAMETERS OUT
 * @param output buffer storing the result, null string "" on failure
 *
 * RETURNS
 * @return EOK on success
 * @return EINVAL if parameters are invalid or the path cannot be made relative
 * @return ENOMEM if memory for parsing relto cannot be allocated
 * @return ENAMETOOLONG if a directory name in relto exceeds DIR_NAMELEN
 * @return EILSEQ if a directory name in relto contains invalid characters
 */
int FAT_make_path_relative(const char *directory, const char *relto, char *output);

/**
 * @brief FAT_check_character checks if a character is valid for a FAT name.
 *
 * PARAMETERS IN
 * @param chk character to be checked
 *
 * RETURNS
 * @return EOK if the character is valid
 * @return EINVAL if the character is not valid
 */
int FAT_check_character(char chk);

#endif
