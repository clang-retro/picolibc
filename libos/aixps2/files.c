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

#include "local-aixps2.h"
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* <sys/fcntl.h> on AIX PS/2: the System V values, except for O_NOCTTY,
 * O_SYNC and O_NONBLOCK (O_NDELAY with the BSD flavour bit). */
#define AIXPS2_O_APPEND   0000010
#define AIXPS2_O_NONBLOCK 0000104
#define AIXPS2_O_NOCTTY   0000200
#define AIXPS2_O_CREAT    0000400
#define AIXPS2_O_TRUNC    0001000
#define AIXPS2_O_EXCL     0002000
#define AIXPS2_O_SYNC     0200000

int
open(const char *path, int flags, ...)
{
    mode_t mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    long f = flags & O_ACCMODE;
    if (flags & O_APPEND)
        f |= AIXPS2_O_APPEND;
    if (flags & O_SYNC)
        f |= AIXPS2_O_SYNC;
    if (flags & O_NONBLOCK)
        f |= AIXPS2_O_NONBLOCK;
    if (flags & O_CREAT)
        f |= AIXPS2_O_CREAT;
    if (flags & O_TRUNC)
        f |= AIXPS2_O_TRUNC;
    if (flags & O_EXCL)
        f |= AIXPS2_O_EXCL;
    if (flags & O_NOCTTY)
        f |= AIXPS2_O_NOCTTY;
    return (int)__aixps2_call(__AIXPS2_SYS_open, path, f, mode);
}

int
close(int fd)
{
    return (int)__aixps2_call(__AIXPS2_SYS_close, fd, 0, 0);
}

ssize_t
read(int fd, void *buf, size_t n)
{
    return __aixps2_call(__AIXPS2_SYS_read, fd, buf, n);
}

ssize_t
write(int fd, const void *buf, size_t n)
{
    return __aixps2_call(__AIXPS2_SYS_write, fd, buf, n);
}

off_t
lseek(int fd, off_t off, int whence)
{
    return __aixps2_call(__AIXPS2_SYS_lseek, fd, off, whence);
}

int
unlink(const char *path)
{
    return (int)__aixps2_call(__AIXPS2_SYS_unlink, path, 0, 0);
}

int
rmdir(const char *path)
{
    return (int)__aixps2_call(__AIXPS2_SYS_rmdir, path, 0, 0);
}

int
mkdir(const char *path, mode_t mode)
{
    return (int)__aixps2_call(__AIXPS2_SYS_mkdir, path, mode, 0);
}

int
rename(const char *from, const char *to)
{
    return (int)__aixps2_call(__AIXPS2_SYS_rename, from, to, 0);
}

int
chdir(const char *path)
{
    return (int)__aixps2_call(__AIXPS2_SYS_chdir, path, 0, 0);
}

int
access(const char *path, int mode)
{
    return (int)__aixps2_call(__AIXPS2_SYS_access, path, mode, 0);
}

pid_t
getpid(void)
{
    return (pid_t)__aixps2_call(__AIXPS2_SYS_getpid, 0, 0, 0);
}

int
kill(pid_t pid, int sig)
{
    return (int)__aixps2_call(__AIXPS2_SYS_kill, pid, sig, 0);
}

/* The BSD call, with a struct timeval of two longs. */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    long t[2];
    if (__aixps2_call(__AIXPS2_SYS_gettimeofday, t, 0, 0) < 0)
        return -1;
    if (tv) {
        tv->tv_sec = (time_t)(unsigned long)t[0];
        tv->tv_usec = t[1];
    }
    return 0;
}

void
_exit(int status)
{
    for (;;)
        __aixps2_call(__AIXPS2_SYS_exit, status, 0, 0);
}

/* The heap grows from the end of the bss with brk(). */
extern char  _end[];
static char *cur_brk;

void *
sbrk(ptrdiff_t incr)
{
    if (!cur_brk)
        cur_brk = (char *)(((uintptr_t)_end + 15) & ~(uintptr_t)15);
    char *old = cur_brk;
    if (incr && __aixps2_call(__AIXPS2_SYS_brk, old + incr, 0, 0) < 0) {
        errno = ENOMEM;
        return (void *)-1;
    }
    cur_brk = old + incr;
    return old;
}
