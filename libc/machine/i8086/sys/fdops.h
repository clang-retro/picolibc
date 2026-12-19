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

/* Descriptors that are not DOS handles. A library that makes other
 * descriptors, such as the sockets of a network stack, gives them numbers
 * from __MSDOS_FDOPS_BASE to 255 and sets
 * __msdos_fdops. Then read, write, close, fcntl, ioctl, fstat and isatty
 * send these descriptors to its functions. A function that is null fails
 * with EBADF (ENOTTY for ioctl). */

#ifndef _SYS_FDOPS_H_
#define _SYS_FDOPS_H_

#include <sys/cdefs.h>
#include <sys/types.h>

_BEGIN_STD_C

struct stat;

struct __msdos_fdops {
    ssize_t (*read)(int fd, void *buf, size_t count);
    ssize_t (*write)(int fd, const void *buf, size_t count);
    int     (*close)(int fd);
    /* fcntl: the argument is an int or a pointer, as a long. */
    int     (*fcntl)(int fd, int cmd, long arg);
    int     (*ioctl)(int fd, unsigned long request, void *arg);
    int     (*fstat)(int fd, struct stat *st);
};

/* DOS gives the lowest free handle, and a program has at most 20 unless
 * it asks DOS for more (INT 21h function 67h); FILES= in CONFIG.SYS is
 * at most 255. Thus the handles of a program stay below this base. Up to
 * 0xc0 + 63 is FD_SETSIZE (256), so select takes these descriptors. */
#define __MSDOS_FDOPS_BASE 0xc0
#define __MSDOS_FDOPS_END  0x100

extern const struct __msdos_fdops *__msdos_fdops;

/* True if fd is one of the descriptors of __msdos_fdops. */
#define __MSDOS_FDOPS_FD(fd)                                                       \
    (__msdos_fdops != 0 && (fd) >= __MSDOS_FDOPS_BASE && (fd) < __MSDOS_FDOPS_END)

_END_STD_C

#endif /* _SYS_FDOPS_H_ */
