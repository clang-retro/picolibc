/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided
 *    with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
 * OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* <dir.h> of Turbo C and Borland C++: directories, drives, file search
 * and path names. */

#ifndef _DIR_H_
#define _DIR_H_

#include <sys/cdefs.h>
#include <stdlib.h>
#include <unistd.h>

_BEGIN_STD_C

/* The sizes of the parts of a path, with the NUL. */
#define MAXPATH  80
#define MAXDRIVE 3
#define MAXDIR   66
#define MAXFILE  9
#define MAXEXT   5

/* The bits that fnsplit returns: the parts that the path has. */
#define WILDCARDS 0x01
#define EXTENSION 0x02
#define FILENAME  0x04
#define DIRECTORY 0x08
#define DRIVE     0x10

/* The file attributes for findfirst. */
#ifndef FA_RDONLY
#define FA_RDONLY 0x01
#define FA_HIDDEN 0x02
#define FA_SYSTEM 0x04
#define FA_LABEL  0x08
#define FA_DIREC  0x10
#define FA_ARCH   0x20
#endif

/* A file that findfirst or findnext found. It is the DOS disk transfer
 * area: findnext uses ff_reserved. */
struct ffblk {
    char     ff_reserved[21];
    char     ff_attrib;
    unsigned ff_ftime;
    unsigned ff_fdate;
    long     ff_fsize;
    char     ff_name[13];
};

/* Make directory __path. In the DOS compilers mkdir takes no mode; see
 * <direct.h>. */
int _mkdir(const char *__path);
#ifndef mkdir
#define __DOS_MKDIR(__a, __b, __f, ...) __f
#define mkdir(...)                      __DOS_MKDIR(__VA_ARGS__, mkdir, _mkdir, )(__VA_ARGS__)
#endif

/* Find the first file that matches __path (wildcards are permitted) and
 * __attrib (the FA_ bits of the hidden, system and directory files to
 * find too). Return 0, or -1 and set errno. */
int   findfirst(const char *__path, struct ffblk *__ffblk, int __attrib);
/* Find the next file of the findfirst call that filled *__ffblk. */
int   findnext(struct ffblk *__ffblk);
/* Make a path in __path from the parts. A null or empty part is left
 * out. */
void  fnmerge(char *__path, const char *__drive, const char *__dir, const char *__name,
              const char *__ext);
/* Split __path into its parts (each part can be a null pointer). Return
 * the WILDCARDS, EXTENSION, FILENAME, DIRECTORY and DRIVE bits. */
int   fnsplit(const char *__path, char *__drive, char *__dir, char *__name, char *__ext);
/* Put the current directory of __drive (0 the current drive, 1 is A:)
 * in __dir, without the drive and the first backslash. Return 0 or -1. */
int   getcurdir(int __drive, char *__dir);
/* Return the current drive: 0 is A:. */
int   getdisk(void);
/* Make __drive (0 is A:) the current drive. Return the number of
 * drives. */
int   setdisk(int __drive);
/* Find __file in the current directory and then in the directories of
 * PATH. Return its path in a static buffer, or NULL. */
char *searchpath(const char *__file);

_END_STD_C

#endif /* _DIR_H_ */
