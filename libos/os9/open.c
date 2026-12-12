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

#include "local-os9.h"
#include <fcntl.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Returns the OS-9 file attributes for the POSIX mode bits: the owner and
 * the public ("other") permissions. OS-9 has no group permissions.
 */
static unsigned
os9_attributes(mode_t mode)
{
    unsigned a = 0;
    if (mode & S_IRUSR)
        a |= OS9_ATTR_OREAD;
    if (mode & S_IWUSR)
        a |= OS9_ATTR_OWRITE;
    if (mode & S_IXUSR)
        a |= OS9_ATTR_OEXEC;
    if (mode & S_IROTH)
        a |= OS9_ATTR_PREAD;
    if (mode & S_IWOTH)
        a |= OS9_ATTR_PWRITE;
    if (mode & S_IXOTH)
        a |= OS9_ATTR_PEXEC;
    return a;
}

/*
 * Opens or creates the file at path. O_CREAT uses I$Create when the file
 * isn't there; O_TRUNC sets the size of an existing file to 0.
 */
int
open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
    }

    unsigned access;
    switch (flags & O_ACCMODE) {
    case O_RDONLY:
        access = OS9_READ;
        break;
    case O_WRONLY:
        access = OS9_WRITE;
        break;
    default:
        access = OS9_READ | OS9_WRITE;
        break;
    }
    if (flags & O_DIRECTORY)
        access |= OS9_DIR;

    struct __os9_regs r = { .d0 = access, .a0 = (void *)path };
    int               err = __OS9_CALL(I_Open, r);
    if (!err && (flags & O_CREAT) && (flags & O_EXCL)) {
        r.d1 = 0;
        __OS9_CALL(I_Close, r);
        errno = EEXIST;
        return -1;
    }
    if (err == E_PNNF && (flags & O_CREAT)) {
        r = (struct __os9_regs) { .d0 = access & ~OS9_DIR,
                                  .d1 = os9_attributes(mode),
                                  .a0 = (void *)path };
        err = __OS9_CALL(I_Create, r);
    } else if (!err && (flags & O_TRUNC) && (access & OS9_WRITE)) {
        int               fd = (unsigned short)r.d0;
        struct __os9_regs t = { .d0 = fd, .d1 = SS_Size, .d2 = 0 };
        int               terr = __OS9_CALL(I_SetStt, t);
        if (terr) {
            struct __os9_regs c = { .d0 = fd };
            __OS9_CALL(I_Close, c);
            return __os9_error(terr);
        }
    }
    if (err)
        return __os9_error(err);

    int fd = (unsigned short)r.d0;
    if (fd < __OS9_MAX_PATHS)
        __os9_fd_flags[fd] = (flags & O_APPEND) ? __OS9_FD_APPEND : 0;
    return fd;
}
