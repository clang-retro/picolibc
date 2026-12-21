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
 * The calls that UnixWare and OpenServer number differently. The first
 * call asks the kernel for its name (utssys, which both number 57):
 * OpenServer gives "SCO_SV", UnixWare "UNIX_SV". Then each call uses the
 * number of that system:
 *
 *   call          UnixWare (SVR4)       OpenServer (iBCS2 and Xenix)
 *   lstat         88                    91
 *   symlink       89                    90
 *   readlink      90                    92
 *   fchmod        93                    none (ENOSYS)
 *   statvfs       103, fstatvfs 104     statfs 35, fstatfs 38
 *   rename        134                   0x3028 (Xenix 48)
 *   gettimeofday  156 (microseconds)    0x0b28 (Xenix ftime, ms)
 *   ftruncate     fcntl 62, F_FREESP    0x0a28 (Xenix chsize)
 *   sleep         poll 87               0x0c28 (Xenix nap), in sysv386.c
 *
 * A Xenix call has its number in the high byte of eax and 40 (0x28) in
 * the low byte.
 */

#include "local-sco.h"
#include "../unix/sysv386.h"
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define __SCO_SYS_fcntl  62
#define __SCO_SYS_utssys 57
#define __SCO_F_FREESP   11
#define __SCO_F_WRLCK    2

/* The old struct utsname of utssys: five fields of 9 bytes. */
struct sco_utsname {
    char sysname[9];
    char nodename[9];
    char release[9];
    char version[9];
    char machine[9];
};

/* The SVR4 struct statvfs of UnixWare (calls 103 and 104). */
struct sco_statvfs {
    uint32_t f_bsize;
    uint32_t f_frsize;
    uint32_t f_blocks;
    uint32_t f_bfree;
    uint32_t f_bavail;
    uint32_t f_files;
    uint32_t f_ffree;
    uint32_t f_favail;
    uint32_t f_fsid;
    char     f_basetype[16];
    uint32_t f_flag;
    uint32_t f_namemax;
    char     f_fstr[32];
    uint32_t f_filler[16];
};

_Static_assert(sizeof(struct sco_statvfs) == 156, "struct statvfs is 156 bytes");

/* The SVR4 struct flock (fcntl F_FREESP). */
struct sco_flock {
    int16_t l_type;
    int16_t l_whence;
    int32_t l_start;
    int32_t l_len;
    int32_t l_sysid;
    int32_t l_pid;
    int32_t l_pad[4];
};

/* Tells if the kernel is OpenServer's (1) or UnixWare's (0). Asks the
   kernel once; a failure counts as UnixWare. */
int
__sco_openserver(void)
{
    static int variant = -1;
    if (variant < 0) {
        struct sco_utsname u;
        int                e = errno;
        memset(&u, 0, sizeof(u));
        variant
            = __sco_call(__SCO_SYS_utssys, &u, 0, 0) >= 0 && strncmp(u.sysname, "SCO_SV", 6) == 0;
        errno = e;
    }
    return variant;
}

/* Selects the call number of the system: UnixWare's uw or OpenServer's os. */
#define SCO_NR(uw, os) (__sco_openserver() ? (long)(os) : (long)(uw))

/* Makes the symbolic link path that holds the text target. */
int
symlink(const char *target, const char *path)
{
    return (int)__sco_call(SCO_NR(89, 90), target, path, 0);
}

/* Puts the text of the symbolic link path in buf, with no NUL. */
ssize_t
readlink(const char * restrict path, char * restrict buf, size_t size)
{
    return (ssize_t)__sco_call(SCO_NR(90, 92), path, buf, size);
}

/* Changes the mode of the open file fd. OpenServer has no such call. */
int
fchmod(int fd, mode_t mode)
{
    if (__sco_openserver()) {
        errno = ENOSYS;
        return -1;
    }
    return (int)__sco_call(93, fd, mode, 0);
}

/* Gives the file from the new name to; replaces a file at to. */
int
rename(const char *from, const char *to)
{
    return (int)__sco_call(SCO_NR(134, 0x3028), from, to, 0);
}

/* Fills st from the statvfs of UnixWare. */
static void
from_statvfs(const struct sco_statvfs *s, struct statvfs *st)
{
    memset(st, 0, sizeof(*st));
    st->f_bsize = s->f_bsize;
    st->f_frsize = s->f_frsize;
    st->f_blocks = s->f_blocks;
    st->f_bfree = s->f_bfree;
    st->f_bavail = s->f_bavail;
    st->f_files = s->f_files;
    st->f_ffree = s->f_ffree;
    st->f_favail = s->f_favail;
    st->f_fsid = s->f_fsid;
    st->f_flag = s->f_flag;
    st->f_namemax = s->f_namemax;
}

/* Gets the status of the file system of path (by_fd 0) or of the open
   file fd (by_fd 1). */
static int
sco_statvfs(long arg, int by_fd, struct statvfs *st)
{
    if (__sco_openserver()) {
        return __sysv_statfs(by_fd ? 38 : 35, arg, st);
    } else {
        struct sco_statvfs s;
        if (__sco_call(by_fd ? 104 : 103, arg, &s, 0) < 0)
            return -1;
        from_statvfs(&s, st);
    }
    return 0;
}

/* Gets the status of the file system that holds path. */
int
statvfs(const char * restrict path, struct statvfs * restrict st)
{
    return sco_statvfs((long)path, 0, st);
}

/* Gets the status of the file system that holds the open file fd. */
int
fstatvfs(int fd, struct statvfs *st)
{
    return sco_statvfs(fd, 1, st);
}

/* Sets the size of the open file fd to len. */
int
ftruncate(int fd, off_t len)
{
    if (len < 0 || len > INT32_MAX) {
        errno = EINVAL;
        return -1;
    }
    if (__sco_openserver())
        return (int)__sco_call(0x0a28, fd, (long)len, 0);
    struct sco_flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = __SCO_F_WRLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start = (int32_t)len;
    fl.l_len = 0;
    return (int)__sco_call(__SCO_SYS_fcntl, fd, __SCO_F_FREESP, &fl);
}

/* Sets the size of the file path to len. */
int
truncate(const char *path, off_t len)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0)
        return -1;
    int r = ftruncate(fd, len);
    int e = errno;
    close(fd);
    errno = e;
    return r;
}

/* Gets the time: microseconds on UnixWare, milliseconds on OpenServer. */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    struct timeval t;
    if (__sco_openserver()) {
        /* struct timeb: time (4 bytes), millitm, timezone, dstflag. */
        unsigned char tb[12];
        uint32_t      sec;
        uint16_t      ms;
        if (__sco_call(0x0b28, tb, 0, 0) < 0)
            return -1;
        memcpy(&sec, tb, 4);
        memcpy(&ms, tb + 4, 2);
        t.tv_sec = (time_t)sec;
        t.tv_usec = (suseconds_t)ms * 1000;
    } else {
        int32_t tv32[2];
        if (__sco_call(156, tv32, 0, 0) < 0)
            return -1;
        t.tv_sec = (time_t)(uint32_t)tv32[0];
        t.tv_usec = tv32[1];
    }
    if (tv)
        *tv = t;
    return 0;
}
