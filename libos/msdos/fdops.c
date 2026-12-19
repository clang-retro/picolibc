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

/* The descriptors that are not DOS handles (see <sys/fdops.h>), and
 * fcntl for all descriptors. */

#include "local-msdos.h"
#include <fcntl.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/ioctl.h>

const struct __msdos_fdops *__msdos_fdops;

/* Checks that fd is an open DOS handle. Returns 0, or -1 with EBADF. */
static int
dos_handle_open(int fd)
{
    if (fd < 0 || __msdos_isdevice(fd) < 0) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

/* File control. For a DOS handle: F_DUPFD gives the lowest handle that is
 * not less than the argument; F_GETFD and F_SETFD keep no flags; F_GETFL
 * gives O_RDWR with O_APPEND and the text mode of the handle; F_SETFL
 * accepts the flags and changes O_APPEND. Descriptors of __msdos_fdops
 * go to its fcntl. */
int
fcntl(int fd, int cmd, ...)
{
    va_list ap;
    va_start(ap, cmd);
    long arg = 0;
    if (cmd == F_DUPFD || cmd == F_SETFD || cmd == F_SETFL)
        arg = va_arg(ap, int);
    va_end(ap);

    if (__MSDOS_FDOPS_FD(fd)) {
        if (!__msdos_fdops->fcntl) {
            errno = EBADF;
            return -1;
        }
        return __msdos_fdops->fcntl(fd, cmd, arg);
    }
    if (dos_handle_open(fd))
        return -1;
    int flags = __msdos_fdflags(fd);
    switch (cmd) {
    case F_DUPFD: {
        /* DOS gives the lowest free handle; keep the ones below arg until
         * a handle at or above arg comes. */
        int held[32];
        int n = 0;
        int nfd;
        for (;;) {
            nfd = dup(fd);
            if (nfd < 0 || nfd >= arg || n == 32)
                break;
            held[n++] = nfd;
        }
        while (n > 0)
            close(held[--n]);
        if (nfd >= 0 && nfd < arg) {
            close(nfd);
            errno = EMFILE;
            return -1;
        }
        return nfd;
    }
    case F_GETFD:
    case F_SETFD:
        return 0;
    case F_GETFL:
        return O_RDWR | ((flags & __MSDOS_FD_APPEND) ? O_APPEND : 0)
            | ((flags & __MSDOS_FD_TEXT) ? O_TEXT : O_BINARY);
    case F_SETFL:
        __msdos_set_fdflags(
            fd, (flags & ~__MSDOS_FD_APPEND) | ((arg & O_APPEND) ? __MSDOS_FD_APPEND : 0));
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}

#ifndef __I86__
/* 32-bit DOS: the ioctl of <sys/ioctl.h>. Only the descriptors of
 * __msdos_fdops have requests; a DOS handle gives ENOTTY. The 16-bit
 * target has the DOS ioctl (INT 21h function 44h) in dosio.c. */
int
ioctl(int fd, unsigned long op, void *param)
{
    if (__MSDOS_FDOPS_FD(fd) && __msdos_fdops->ioctl)
        return __msdos_fdops->ioctl(fd, op, param);
    errno = ENOTTY;
    return -1;
}
#endif
