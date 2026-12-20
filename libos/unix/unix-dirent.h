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

/*
 * getentropy for the UNIX layers (IRIX, Solaris and the BSDs): read the
 * bytes from /dev/urandom, or from /dev/random on a system without it.
 * arc4random (and thus C++'s std::random_device on the BSDs) gets its
 * seed here. The kernels of the older releases have no getentropy or
 * getrandom call, but each has one of the two devices.
 */

/*
 * What a system layer gives the directory streams of unix-dirent.c. The
 * UNIX layers (IRIX, Solaris, the BSDs) and SCO use them.
 */

#ifndef _UNIX_DIRENT_H_
#define _UNIX_DIRENT_H_

#include <stddef.h>
#include <sys/types.h>

/* Read raw directory entries of the open directory fd into buf. Returns
 * the number of bytes, 0 at the end, or -1 on error. */
ssize_t __unix_getdents(int fd, char *buf, size_t n);

/* Decode the raw directory entry at rec into *d. Returns the size of the
 * raw entry, or 0 if the entry is not valid. */
struct dirent;
size_t __unix_dirent(const char *rec, struct dirent *d);

#endif /* _UNIX_DIRENT_H_ */
