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
 * The System V calls of the i386 systems that take them through the
 * lcall $7,$0 gate with the System V Release 3 numbers: SCO UnixWare and
 * OpenServer, and AIX PS/2. These are directories, links, modes and times
 * of files, pause, sleep and the System V statfs (link 9, chmod 15,
 * pause 29, utime 30, statfs 35, fstatfs 38, fcntl 62, getdents 81,
 * poll 87).
 * opendir, readdir and the rest come from unix-dirent.c, which reads the
 * entries with __unix_getdents and decodes them with __unix_dirent.
 */

#if defined(__SCO__)
#include "../sco/local-sco.h"
#define sysv_call(n, a, b, c)     __sco_call(n, a, b, c)
#define sysv_call4(n, a, b, c, d) __sco_call4(n, a, b, c, d)
#elif defined(__AIXPS2__)
#include "../aixps2/local-aixps2.h"
#define sysv_call(n, a, b, c)     __aixps2_call(n, a, b, c)
#define sysv_call4(n, a, b, c, d) __aixps2_call4(n, a, b, c, d)
#else
#error "sysv386.c: SCO and AIX PS/2 only"
#endif
#include "unix-dirent.h"
#include "sysv386.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define SYSV_link     9
#define SYSV_chmod    15
#define SYSV_pause    29
#define SYSV_utime    30
#define SYSV_fcntl    62
#define SYSV_getdents 81
#define SYSV_poll     87

/* The System V struct statfs (statfs 35 and fstatfs 38). */
struct sysv_statfs {
    int16_t f_fstyp;
    int32_t f_bsize;
    int32_t f_frsize;
    int32_t f_blocks;
    int32_t f_bfree;
    int32_t f_files;
    int32_t f_ffree;
    char    f_fname[6];
    char    f_fpack[6];
};

/* Makes the hard link to for the file from. */
int
link(const char *from, const char *to)
{
    return (int)sysv_call(SYSV_link, from, to, 0);
}

/* Changes the mode of the file path to mode. */
int
chmod(const char *path, mode_t mode)
{
    return (int)sysv_call(SYSV_chmod, path, mode, 0);
}

/* Sets the access and change times of the file path, in whole seconds
   (utime). With times NULL, sets them to the current time. */
int
utimes(const char *path, const struct timeval times[2])
{
    long t[2];
    if (!times)
        return (int)sysv_call(SYSV_utime, path, 0, 0);
    t[0] = (long)times[0].tv_sec;
    t[1] = (long)times[1].tv_sec;
    return (int)sysv_call(SYSV_utime, path, t, 0);
}

/* Waits for a signal. */
int
pause(void)
{
    return (int)sysv_call(SYSV_pause, 0, 0, 0);
}

/* Sleeps for ms milliseconds: poll with no files. OpenServer has the
   Xenix nap call (0x0c28) in place of poll. */
static long
sleep_ms(long ms)
{
#if defined(__SCO__)
    if (__sco_openserver())
        return sysv_call(0x0c28, ms, 0, 0);
#endif
    return sysv_call(SYSV_poll, 0, 0, ms);
}

/* Suspends the process (not the thread) for the time in req, in whole
   milliseconds. */
int
__unix_nanosleep(const struct timespec *req, struct timespec *rem)
{
    long long ms = (long long)req->tv_sec * 1000 + (req->tv_nsec + 999999) / 1000000;
    while (ms > 0) {
        long step = ms > 0x7fffffffLL ? 0x7fffffffL : (long)ms;
        if (sleep_ms(step) < 0)
            return -1;
        ms -= step;
    }
    if (rem)
        rem->tv_sec = rem->tv_nsec = 0;
    return 0;
}

/* Gets the status of a file system with the System V statfs: of the path
   arg (call 35) or of the open file arg (call 38). */
int
__sysv_statfs(long call, long arg, struct statvfs *st)
{
    struct sysv_statfs s;
    if (sysv_call4(call, arg, &s, sizeof(s), 0) < 0)
        return -1;
    memset(st, 0, sizeof(*st));
    st->f_bsize = (unsigned long)s.f_bsize;
    st->f_frsize = (unsigned long)(s.f_frsize ? s.f_frsize : s.f_bsize);
    st->f_blocks = (fsblkcnt_t)(uint32_t)s.f_blocks;
    st->f_bfree = (fsblkcnt_t)(uint32_t)s.f_bfree;
    st->f_bavail = st->f_bfree;
    st->f_files = (fsfilcnt_t)(uint32_t)s.f_files;
    st->f_ffree = (fsfilcnt_t)(uint32_t)s.f_ffree;
    st->f_favail = st->f_ffree;
    st->f_namemax = 14;
    return 0;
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
    return (int)sysv_call(SYSV_fcntl, fd, cmd, arg);
}

/* Reads raw directory entries of the open directory fd into buf. */
ssize_t
__unix_getdents(int fd, char *buf, size_t n)
{
    return (ssize_t)sysv_call(SYSV_getdents, fd, buf, n);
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
