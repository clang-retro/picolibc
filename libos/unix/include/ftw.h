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

#ifndef _FTW_H_
#define _FTW_H_

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/stat.h>

_BEGIN_STD_C

/* The kinds of object that ftw and nftw give to the function. */
#define FTW_F   1 /* a file */
#define FTW_D   2 /* a directory */
#define FTW_DNR 3 /* a directory that cannot be read */
#define FTW_DP  4 /* a directory, after its contents (FTW_DEPTH) */
#define FTW_NS  5 /* an object that stat cannot get */
#define FTW_SL  6 /* a symbolic link (FTW_PHYS) */
#define FTW_SLN 7 /* a symbolic link to nothing */

/* The flags of nftw. */
#define FTW_PHYS  0x01 /* do not follow symbolic links */
#define FTW_MOUNT 0x02 /* stay on the same file system */
#define FTW_DEPTH 0x04 /* give a directory after its contents */
#define FTW_CHDIR 0x08 /* change to each directory */

/* The position of an object in the walk. */
struct FTW {
    int base;  /* offset of the name in the path */
    int level; /* depth below the start */
};

int ftw(const char *, int (*)(const char *, const struct stat *, int), int);
int nftw(const char *, int (*)(const char *, const struct stat *, int, struct FTW *), int, int);

_END_STD_C

#endif /* _FTW_H_ */
