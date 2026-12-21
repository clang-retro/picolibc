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

#include "local-os2.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <utime.h>

/* picolibc's headers may not define these. */
#ifndef UTIME_NOW
#define UTIME_NOW ((1L << 30) - 1L)
#endif
#ifndef UTIME_OMIT
#define UTIME_OMIT ((1L << 30) - 2L)
#endif

/* Whether path names a file without the directory of dirfd: an absolute
 * path, a path with a drive, or dirfd AT_FDCWD. Other directories are not
 * supported. */
static int
plain_path(int dirfd, const char *path)
{
    if (dirfd == AT_FDCWD || path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':'))
        return 1;
    errno = ENOSYS;
    return 0;
}

/* Set or clear the read-only attribute of the FILESTATUS in fs: OS/2 keeps
 * one permission, set when no write permission is given. */
static void
set_mode(struct __os2_filestatus *fs, mode_t mode)
{
    if (mode & 0222)
        fs->attr &= ~__OS2_FILE_READONLY;
    else
        fs->attr |= __OS2_FILE_READONLY;
    /* Zero dates and times are left as they are. */
    fs->cdate = fs->ctime = fs->adate = fs->atime = fs->wdate = fs->wtime = 0;
}

/* Change the read-only attribute of a file: DosSetFileMode on 16-bit OS/2,
 * whose DosSetPathInfo does not set attributes, and DosSetPathInfo on
 * 32-bit OS/2. */
int
chmod(const char *path, mode_t mode)
{
#ifndef __i386__
    __os2_word attr;
    __os2_ret  r = DosQFileMode(path, &attr, 0);
    if (r == 0) {
        /* Not the directory bit, which DosSetFileMode refuses. */
        attr &= ~__OS2_FILE_DIRECTORY;
        if (mode & 0222)
            attr &= ~__OS2_FILE_READONLY;
        else
            attr |= __OS2_FILE_READONLY;
        r = DosSetFileMode(path, attr, 0);
    }
    return r ? __os2_error(r) : 0;
#else
    struct __os2_filestatus fs;
    __os2_ret               r = __os2_pathinfo(path, &fs);
    if (r == 0) {
        set_mode(&fs, mode);
        r = __os2_setpathinfo(path, &fs);
    }
    return r ? __os2_error(r) : 0;
#endif
}

/* chmod() for a path; dirfd must be AT_FDCWD, or the path absolute. */
int
fchmodat(int dirfd, const char *path, mode_t mode, int flags)
{
    (void)flags;
    if (!plain_path(dirfd, path))
        return -1;
    return chmod(path, mode);
}

/* Change the read-only attribute of an open file (DosSetFileInfo). 16-bit
 * OS/2 has no call for it. */
int
fchmod(int fd, mode_t mode)
{
#ifndef __i386__
    (void)fd;
    (void)mode;
    errno = ENOSYS;
    return -1;
#else
    struct __os2_filestatus fs;
    __os2_ret               r = __os2_fileinfo((__os2_handle)fd, &fs);
    if (r == 0) {
        set_mode(&fs, mode);
        r = __os2_setfileinfo((__os2_handle)fd, &fs);
    }
    return r ? __os2_error(r) : 0;
#endif
}

/* The FDATE and FTIME of a time, the inverse of __os2_unix_time: local
 * time taken as UTC, to 2 seconds, from 1980 to 2107. Returns 0, or -1
 * with errno set for a time after 2107. */
static int
to_os2_time(time_t t, unsigned short *date, unsigned short *time)
{
    if (t < 315532800)
        t = 315532800; /* 1980-01-01 */
    long days = (long)(t / 86400);
    long secs = (long)(t % 86400);
    /* Days since 1970 to a date, after Howard Hinnant's civil_from_days. */
    long z = days + 719468;
    long era = z / 146097;
    long doe = z - era * 146097;
    long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    long mp = (5 * doy + 2) / 153;
    int  d = (int)(doy - (153 * mp + 2) / 5 + 1);
    int  m = mp < 10 ? (int)mp + 3 : (int)mp - 9;
    long y = yoe + era * 400 + (m <= 2);
    if (y > 2107) {
        errno = EINVAL;
        return -1;
    }
    *date = (unsigned short)(((y - 1980) << 9) | (m << 5) | d);
    *time = (unsigned short)(((secs / 3600) << 11) | (((secs / 60) % 60) << 5) | ((secs % 60) / 2));
    return 0;
}

/* Set the last write time of an open file, and leave the rest. */
static int
set_time(int fd, time_t t)
{
    struct __os2_filestatus fs;
    __os2_ret               r = __os2_fileinfo((__os2_handle)fd, &fs);
    if (r)
        return __os2_error(r);
    fs.cdate = fs.ctime = fs.adate = fs.atime = 0;
    if (to_os2_time(t, &fs.wdate, &fs.wtime) < 0)
        return -1;
    r = __os2_setfileinfo((__os2_handle)fd, &fs);
    return r ? __os2_error(r) : 0;
}

/* Set the last write time of a file by its name. */
static int
set_path_time(const char *path, time_t t)
{
    struct __os2_filestatus fs;
    __os2_ret               r = __os2_pathinfo(path, &fs);
    if (r)
        return __os2_error(r);
    fs.cdate = fs.ctime = fs.adate = fs.atime = 0;
    if (to_os2_time(t, &fs.wdate, &fs.wtime) < 0)
        return -1;
    r = __os2_setpathinfo(path, &fs);
    return r ? __os2_error(r) : 0;
}

/* The current time, in seconds. */
static time_t
now(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec;
}

/* Set the last write time of an open file; the access time is not kept. */
int
futimens(int fd, const struct timespec times[2])
{
    if (times == NULL || times[1].tv_nsec == UTIME_NOW)
        return set_time(fd, now());
    if (times[1].tv_nsec == UTIME_OMIT)
        return 0;
    return set_time(fd, times[1].tv_sec);
}

/* futimens() for a path; dirfd must be AT_FDCWD, or the path absolute. */
int
utimensat(int dirfd, const char *path, const struct timespec times[2], int flags)
{
    (void)flags;
    if (!plain_path(dirfd, path))
        return -1;
    if (times != NULL && times[1].tv_nsec == UTIME_OMIT)
        return access(path, F_OK);
    return set_path_time(path,
                         times == NULL || times[1].tv_nsec == UTIME_NOW ? now() : times[1].tv_sec);
}

/* Set the last write time of a file, to the second. */
int
utimes(const char *path, const struct timeval times[2])
{
    return set_path_time(path, times ? times[1].tv_sec : now());
}

/* Set the last write time of a file. */
int
utime(const char *path, const struct utimbuf *times)
{
    return set_path_time(path, times ? times->modtime : now());
}

/* Change the size of a file by its name. */
int
truncate(const char *path, off_t length)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0)
        return -1;
    int ret = ftruncate(fd, length);
    close(fd);
    return ret;
}
