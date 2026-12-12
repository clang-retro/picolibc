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
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/*
 * Returns the days from 1970-01-01 to the given Gregorian date.
 */
static long
days_from_civil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    long     era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

/*
 * Returns the time of an OS-9 file date: year - 1900, month, day, hour and
 * minute. Local time is taken as UTC.
 */
static time_t
fd_time(const unsigned char *d, int with_time)
{
    if (!d[1] || !d[2])
        return 0;
    time_t t = (time_t)days_from_civil(1900 + d[0], d[1], d[2]) * 86400;
    if (with_time)
        t += d[3] * 3600 + d[4] * 60;
    return t;
}

/*
 * Fills st from the first 16 bytes of an OS-9 file descriptor sector.
 */
static void
fill(struct stat *st, const unsigned char *fd)
{
    unsigned att = fd[0];
    memset(st, 0, sizeof(*st));
    st->st_mode = (att & OS9_ATTR_DIR) ? S_IFDIR : S_IFREG;
    if (att & OS9_ATTR_OREAD)
        st->st_mode |= S_IRUSR;
    if (att & OS9_ATTR_OWRITE)
        st->st_mode |= S_IWUSR;
    if (att & OS9_ATTR_OEXEC)
        st->st_mode |= S_IXUSR;
    if (att & OS9_ATTR_PREAD)
        st->st_mode |= S_IRGRP | S_IROTH;
    if (att & OS9_ATTR_PWRITE)
        st->st_mode |= S_IWGRP | S_IWOTH;
    if (att & OS9_ATTR_PEXEC)
        st->st_mode |= S_IXGRP | S_IXOTH;
    /* The owner is a group and user number, a byte each. */
    st->st_gid = fd[1];
    st->st_uid = fd[2];
    st->st_nlink = fd[8] ? fd[8] : 1;
    st->st_size = ((off_t)fd[9] << 24) | ((off_t)fd[10] << 16) | ((off_t)fd[11] << 8) | fd[12];
    st->st_mtime = st->st_atime = fd_time(fd + 3, 1);
    unsigned char created[5] = { fd[13], fd[14], fd[15], 0, 0 };
    st->st_ctime = fd_time(created, 0);
    st->st_blksize = 256;
    st->st_blocks = (st->st_size + 511) / 512;
}

/*
 * Returns information about the open path fd. A path without a file
 * descriptor sector (a terminal or other device) is a character device.
 */
int
fstat(int fd, struct stat *st)
{
    int f = __os9_fd(fd);
    if (f < 0)
        return -1;
    unsigned char     buf[16];
    struct __os9_regs r = { .d0 = fd, .d1 = SS_FD, .d2 = sizeof(buf), .a0 = buf };
    if ((f & __OS9_FD_TTY) || __OS9_CALL(I_GetStt, r)) {
        memset(st, 0, sizeof(*st));
        st->st_mode = S_IFCHR | S_IRUSR | S_IWUSR;
        st->st_nlink = 1;
        return 0;
    }
    fill(st, buf);
    return 0;
}

/*
 * Returns information about the file or directory at path.
 */
int
stat(const char *path, struct stat *st)
{
    struct __os9_regs r = { .d0 = 0, .a0 = (void *)path };
    int               err = __OS9_CALL(I_Open, r);
    if (err) {
        r = (struct __os9_regs) { .d0 = OS9_READ | OS9_DIR, .a0 = (void *)path };
        err = __OS9_CALL(I_Open, r);
    }
    if (err)
        return __os9_error(err);
    int fd = (unsigned short)r.d0;
    int result = fstat(fd, st);
    close(fd);
    return result;
}

/*
 * OS-9 has no symbolic links: the same as stat.
 */
int
lstat(const char *path, struct stat *st)
{
    return stat(path, st);
}
