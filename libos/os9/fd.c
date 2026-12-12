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

/*
 * File descriptors are OS-9 path numbers: 0, 1 and 2 are the standard
 * input, output and error paths. The layer keeps a few flags for each.
 */

#include "local-os9.h"
#include <fcntl.h>
#include <stdarg.h>
#include <unistd.h>

unsigned char __os9_fd_flags[__OS9_MAX_PATHS];

/*
 * Returns the flags of path fd, and finds out the first time if it is a
 * terminal (an SCF device). Returns -1 with errno EBADF for a bad number.
 */
int
__os9_fd(int fd)
{
    if (fd < 0 || fd >= __OS9_MAX_PATHS) {
        errno = EBADF;
        return -1;
    }
    unsigned char f = __os9_fd_flags[fd];
    if (!(f & __OS9_FD_KNOWN)) {
        unsigned char     opt[128];
        struct __os9_regs r = { .d0 = fd, .d1 = SS_Opt, .a0 = opt };
        int               err = __OS9_CALL(I_GetStt, r);
        if (err == E_BPNUM)
            return __os9_error(err);
        f |= __OS9_FD_KNOWN;
        if (!err && opt[0] == OS9_DT_SCF)
            f |= __OS9_FD_TTY;
        __os9_fd_flags[fd] = f;
    }
    return f;
}

/*
 * Returns the size of the file open on path fd, or -1 with errno set.
 */
off_t
__os9_file_size(int fd)
{
    struct __os9_regs r = { .d0 = fd, .d1 = SS_Size };
    int               err = __OS9_CALL(I_GetStt, r);
    if (err)
        return __os9_error(err);
    return (off_t)r.d2;
}

/*
 * Closes path fd.
 */
int
close(int fd)
{
    if (fd < 0 || fd >= __OS9_MAX_PATHS) {
        errno = EBADF;
        return -1;
    }
    struct __os9_regs r = { .d0 = fd };
    int               err = __OS9_CALL(I_Close, r);
    if (err)
        return __os9_error(err);
    __os9_fd_flags[fd] = 0;
    return 0;
}

/*
 * Returns a new path number for the path of fd: the lowest free one.
 */
int
dup(int fd)
{
    if (__os9_fd(fd) < 0)
        return -1;
    struct __os9_regs r = { .d0 = fd };
    int               err = __OS9_CALL(I_Dup, r);
    if (err)
        return __os9_error(err);
    int nfd = (unsigned short)r.d0;
    if (nfd < __OS9_MAX_PATHS)
        __os9_fd_flags[nfd] = __os9_fd_flags[fd];
    return nfd;
}

/*
 * Makes fd2 a copy of fd. I$Dup takes the lowest free path number, so
 * fd2 is closed and the lower free numbers are filled until I$Dup returns
 * fd2.
 */
int
dup2(int fd, int fd2)
{
    if (__os9_fd(fd) < 0)
        return -1;
    if (fd2 < 0 || fd2 >= __OS9_MAX_PATHS) {
        errno = EBADF;
        return -1;
    }
    if (fd == fd2)
        return fd2;
    close(fd2);
    int held[__OS9_MAX_PATHS];
    int nheld = 0, result = -1;
    for (;;) {
        int nfd = dup(fd);
        if (nfd < 0)
            break;
        if (nfd == fd2) {
            result = nfd;
            break;
        }
        held[nheld++] = nfd;
        if (nfd > fd2 || nheld == __OS9_MAX_PATHS) {
            errno = EBADF;
            break;
        }
    }
    int saved = errno;
    while (nheld)
        close(held[--nheld]);
    errno = saved;
    return result;
}

/*
 * Returns 1 if fd is a terminal (an SCF device), else 0 with errno set.
 */
int
isatty(int fd)
{
    int f = __os9_fd(fd);
    if (f < 0)
        return 0;
    if (f & __OS9_FD_TTY)
        return 1;
    errno = ENOTTY;
    return 0;
}

/*
 * F_GETFL, F_SETFL (O_APPEND only), F_GETFD, F_SETFD and F_DUPFD.
 */
int
fcntl(int fd, int cmd, ...)
{
    int f = __os9_fd(fd);
    if (f < 0)
        return -1;
    va_list ap;
    va_start(ap, cmd);
    int arg = va_arg(ap, int);
    va_end(ap);
    switch (cmd) {
    case F_GETFL:
        return O_RDWR | ((f & __OS9_FD_APPEND) ? O_APPEND : 0);
    case F_SETFL:
        if (arg & O_APPEND)
            __os9_fd_flags[fd] |= __OS9_FD_APPEND;
        else
            __os9_fd_flags[fd] &= ~__OS9_FD_APPEND;
        return 0;
    case F_GETFD:
    case F_SETFD:
        return 0;
    case F_DUPFD: {
        int nfd = dup(fd);
        if (nfd >= 0 && nfd < arg) {
            int r = fcntl(fd, F_DUPFD, arg);
            close(nfd);
            return r;
        }
        return nfd;
    }
    default:
        errno = EINVAL;
        return -1;
    }
}
