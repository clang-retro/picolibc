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

#include "local-cpm86.h"
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <utime.h>

/* File modes and times. CP/M keeps one permission: the read-only
 * attribute, bit 7 of the first byte of the type (t1'). A mode with no
 * write bits sets it, and a mode with a write bit clears it. CP/M keeps no
 * file times that a program can set, so the time calls fail with
 * ENOSYS. */

/* Set or clear the read-only attribute of the file in fcb, and keep its
 * other attributes (BDOS function 30). */
static int
set_mode(const struct __cpm_fcb *name, mode_t mode)
{
    struct __cpm_fcb fcb = *name;
    uint8_t          dma[__CPM_RECORD];
    __cpm_bdos(BDOS_SET_DMA, __CPM_PTR(dma));
    uint8_t i = (uint8_t)__cpm_bdos(BDOS_SEARCH_FIRST, __CPM_PTR(&fcb));
    if (i == 0xff) {
        errno = ENOENT;
        return -1;
    }
    fcb = *name;
    /* The name with its attribute bits, from the directory entry. */
    for (int k = 0; k < 11; k++)
        fcb.name[k] = (char)dma[32 * (i & 3) + 1 + k];
    if (mode & 0222)
        fcb.type[0] &= 0x7f;
    else
        fcb.type[0] |= (char)0x80;
    if ((uint8_t)__cpm_bdos(BDOS_SET_ATTR, __CPM_PTR(&fcb)) == 0xff) {
        errno = ENOENT;
        return -1;
    }
    return 0;
}

/* Change the mode of a file: only the write bits count. */
int
chmod(const char *path, mode_t mode)
{
    if (__cpm_drive_path(path) >= 0 || __cpm_device_name(path) != __CPM_DEV_NONE)
        return 0;
    struct __cpm_fcb fcb;
    if (__cpm_parse_name(&fcb, path, 0) < 0)
        return -1;
    return set_mode(&fcb, mode);
}

/* chmod() for an open file. */
int
fchmod(int fd, mode_t mode)
{
    struct __cpm_file *f = __cpm_fd(fd);
    if (f == NULL)
        return -1;
    if (f->device != __CPM_DEV_NONE)
        return 0;
    struct __cpm_fcb fcb;
    memset(&fcb, 0, sizeof(fcb));
    fcb.dr = f->fcb.dr;
    for (int k = 0; k < 11; k++)
        fcb.name[k] = (char)(f->fcb.name[k] & 0x7f);
    return set_mode(&fcb, mode);
}

/* chmod() relative to a directory: CP/M has one directory per drive, so
 * dirfd does not change the result. */
int
fchmodat(int dirfd, const char *path, mode_t mode, int flags)
{
    (void)dirfd;
    (void)flags;
    return chmod(path, mode);
}

/* CP/M can't set file times. */
static int
no_times(void)
{
    errno = ENOSYS;
    return -1;
}

/* Set the times of an open file: not on CP/M. */
int
futimens(int fd, const struct timespec times[2])
{
    (void)times;
    if (__cpm_fd(fd) == NULL)
        return -1;
    return no_times();
}

/* Set the times of a file: not on CP/M. */
int
utimensat(int dirfd, const char *path, const struct timespec times[2], int flags)
{
    (void)dirfd;
    (void)path;
    (void)times;
    (void)flags;
    return no_times();
}

/* Set the times of a file: not on CP/M. */
int
utimes(const char *path, const struct timeval times[2])
{
    (void)path;
    (void)times;
    return no_times();
}

/* Set the times of a file: not on CP/M. */
int
utime(const char *path, const struct utimbuf *times)
{
    (void)path;
    (void)times;
    return no_times();
}
