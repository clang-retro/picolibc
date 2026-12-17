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

#include "local-xbox.h"
#include <fcntl.h>
#include <unistd.h>

/* fd 0, 1 and 2 are the console: reads get the end of the file, and
 * writes go to __xbox_console_write. */
struct __xbox_fd __xbox_fds[__XBOX_MAX_FD] = {
    { NULL, __XBOX_FD_OPEN | __XBOX_FD_CONSOLE },
    { NULL, __XBOX_FD_OPEN | __XBOX_FD_CONSOLE },
    { NULL, __XBOX_FD_OPEN | __XBOX_FD_CONSOLE },
};

/* Return the table entry of FD, or set errno and return NULL. */
struct __xbox_fd *
__xbox_fd(int fd)
{
    if (fd < 0 || fd >= __XBOX_MAX_FD || !(__xbox_fds[fd].flags & __XBOX_FD_OPEN)) {
        errno = EBADF;
        return NULL;
    }
    return &__xbox_fds[fd];
}

/* Put HANDLE in the first free entry and return its number. */
int
__xbox_new_fd(__xbox_handle handle, int flags)
{
    for (int fd = 0; fd < __XBOX_MAX_FD; fd++) {
        if (!(__xbox_fds[fd].flags & __XBOX_FD_OPEN)) {
            __xbox_fds[fd].handle = handle;
            __xbox_fds[fd].flags = flags | __XBOX_FD_OPEN;
            return fd;
        }
    }
    errno = EMFILE;
    return -1;
}

int
close(int fd)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    __xbox_status s = 0;
    if (f->handle) {
        /* Close the handle when no other descriptor uses it. */
        int shared = 0;
        for (int i = 0; i < __XBOX_MAX_FD; i++)
            if (i != fd && (__xbox_fds[i].flags & __XBOX_FD_OPEN)
                && __xbox_fds[i].handle == f->handle)
                shared = 1;
        if (!shared)
            s = NtClose(f->handle);
    }
    f->flags = 0;
    f->handle = NULL;
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

/* Close all of the files, at exit. */
void
__xbox_close_fds(void)
{
    for (int fd = 0; fd < __XBOX_MAX_FD; fd++)
        if (__xbox_fds[fd].handle)
            close(fd);
}

int
dup(int fd)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    return __xbox_new_fd(f->handle, f->flags);
}

int
dup2(int fd, int fd2)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    if (fd2 < 0 || fd2 >= __XBOX_MAX_FD) {
        errno = EBADF;
        return -1;
    }
    if (fd == fd2)
        return fd2;
    if (__xbox_fds[fd2].flags & __XBOX_FD_OPEN)
        close(fd2);
    __xbox_fds[fd2] = *f;
    return fd2;
}

/* stdio asks this for _WIN32 targets: no file is in text mode on the
 * Xbox, so \n is not changed to \r\n. */
int
__win32_is_text(int fd)
{
    (void)fd;
    return 0;
}

int
isatty(int fd)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return 0;
    if (f->flags & __XBOX_FD_CONSOLE)
        return 1;
    errno = ENOTTY;
    return 0;
}

int
fcntl(int fd, int cmd, ...)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    switch (cmd) {
    case F_GETFD:
    case F_SETFD:
        return 0;
    case F_GETFL:
        return O_RDWR | ((f->flags & __XBOX_FD_APPEND) ? O_APPEND : 0);
    default:
        errno = EINVAL;
        return -1;
    }
}
