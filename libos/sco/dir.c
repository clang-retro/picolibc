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
 * Directories, links, modes and times of files: the calls that UnixWare
 * and OpenServer number the same (link 9, chmod 15, utime 30, fcntl 62,
 * getdents 81). opendir, readdir and the rest come from the UNIX layer
 * (../unix/unix-dirent.c), which reads the entries with __unix_getdents
 * and decodes them with __unix_dirent.
 */

#include "local-sco.h"
#include "../unix/unix-dirent.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#define __SCO_SYS_chmod    15
#define __SCO_SYS_utime    30
#define __SCO_SYS_fcntl    62
#define __SCO_SYS_getdents 81

/* Makes the hard link to for the file from. */
int
link(const char *from, const char *to)
{
    return (int)__sco_call(__SCO_SYS_link, from, to, 0);
}

/* Changes the mode of the file path to mode. */
int
chmod(const char *path, mode_t mode)
{
    return (int)__sco_call(__SCO_SYS_chmod, path, mode, 0);
}

/* Sets the access and change times of the file path, in whole seconds
   (utime). With times NULL, sets them to the current time. */
int
utimes(const char *path, const struct timeval times[2])
{
    long t[2];
    if (!times)
        return (int)__sco_call(__SCO_SYS_utime, path, 0, 0);
    t[0] = (long)times[0].tv_sec;
    t[1] = (long)times[1].tv_sec;
    return (int)__sco_call(__SCO_SYS_utime, path, t, 0);
}

/* Controls the open file fd: cmd and its argument are those of SVR4
   (F_DUPFD, F_GETFD, F_SETFD, F_GETFL, F_SETFL have the same values). */
int
fcntl(int fd, int cmd, ...)
{
    va_list ap;
    long    arg;
    va_start(ap, cmd);
    arg = va_arg(ap, long);
    va_end(ap);
    return (int)__sco_call(__SCO_SYS_fcntl, fd, cmd, arg);
}

/* Reads raw directory entries of the open directory fd into buf. */
ssize_t
__unix_getdents(int fd, char *buf, size_t n)
{
    return (ssize_t)__sco_call(__SCO_SYS_getdents, fd, buf, n);
}

/* Decodes the SVR4 directory entry at rec (d_ino, d_off, d_reclen,
   d_name) into *d. Returns the size of the raw entry. */
size_t
__unix_dirent(const char *rec, struct dirent *d)
{
    uint32_t       ino;
    unsigned short reclen;
    size_t         len;
    memcpy(&ino, rec, 4);
    memcpy(&reclen, rec + 8, 2);
    if (reclen < 11)
        return 0;
    len = strnlen(rec + 10, reclen - 10);
    if (len >= sizeof(d->d_name))
        len = sizeof(d->d_name) - 1;
    d->d_ino = (ino_t)ino;
    d->d_type = DT_UNKNOWN;
    memcpy(d->d_name, rec + 10, len);
    d->d_name[len] = '\0';
    return reclen;
}
