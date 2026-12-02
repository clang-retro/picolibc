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

#include "local-bsd.h"
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* <fcntl.h> on the BSDs. */
#define BSD_O_NONBLOCK 0x0004
#define BSD_O_APPEND   0x0008
#define BSD_O_SYNC     0x0080
#define BSD_O_CREAT    0x0200
#define BSD_O_TRUNC    0x0400
#define BSD_O_EXCL     0x0800
#define BSD_O_NOCTTY   0x8000

/* Open a file. Change the flags to the kernel values. */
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
        f |= BSD_O_APPEND;
    if (flags & O_SYNC)
        f |= BSD_O_SYNC;
    if (flags & O_NONBLOCK)
        f |= BSD_O_NONBLOCK;
    if (flags & O_CREAT)
        f |= BSD_O_CREAT;
    if (flags & O_TRUNC)
        f |= BSD_O_TRUNC;
    if (flags & O_EXCL)
        f |= BSD_O_EXCL;
    if (flags & O_NOCTTY)
        f |= BSD_O_NOCTTY;
    return (int)__bsd_call(__BSD_SYS_open, path, f, mode);
}

/* Close a file descriptor. */
int
close(int fd)
{
    return (int)__bsd_call(__BSD_SYS_close, fd, 0, 0);
}

/* Read from a file descriptor. */
ssize_t
read(int fd, void *buf, size_t n)
{
    return __bsd_call(__BSD_SYS_read, fd, buf, n);
}

/* Write to a file descriptor. */
ssize_t
write(int fd, const void *buf, size_t n)
{
    return __bsd_call(__BSD_SYS_write, fd, buf, n);
}

/* Move the file offset. The result is 64 bits. */
off_t
lseek(int fd, off_t off, int whence)
{
    long long o = off;
    long long r;
#ifdef __BSD_LP64
    /* One register for the offset. lseek(fd, pad, off_t, whence) is the
     * call of the older releases; OpenBSD 7.1 and later have
     * lseek(fd, off_t, whence). */
#ifdef __OpenBSD__
    if (__obsd_era >= 4)
        r = __bsd_syscall64(__BSD_SYS_lseek, fd, (long)o, whence, 0, 0, 0);
    else
#endif
        r = __bsd_syscall64(__BSD_SYS_lseek, fd, 0, (long)o, whence, 0, 0);
#else
    /* Two words for the 64-bit offset, in the byte order of the CPU. */
    long hi = (long)(o >> 32);
    long lo = (long)(unsigned long)o;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    long w0 = hi, w1 = lo;
#else
    long w0 = lo, w1 = hi;
#endif
#if defined(__OpenBSD__) && !defined(__BSD_ALIGN64)
    /* OpenBSD 7.1 and later on x86: lseek(fd, off_t, whence). */
    if (__obsd_era >= 4)
        r = __bsd_syscall64(__BSD_SYS_lseek, fd, w0, w1, whence, 0, 0);
    else
#endif
        /* lseek(fd, pad, off_t, whence). For OpenBSD 7.1 and later on the
         * other CPUs, lseek(fd, off_t, whence) has the same words: the
         * kernel aligns the offset to an even word. */
        r = __bsd_syscall64(__BSD_SYS_lseek, fd, 0, w0, w1, whence, 0);
#endif
    if (r < 0)
        return -1;
    if ((off_t)r != r) {
        errno = EOVERFLOW;
        return -1;
    }
    return (off_t)r;
}

/* Remove a file. */
int
unlink(const char *path)
{
    return (int)__bsd_call(__BSD_SYS_unlink, path, 0, 0);
}

/* Remove a directory. */
int
rmdir(const char *path)
{
    return (int)__bsd_call(__BSD_SYS_rmdir, path, 0, 0);
}

/* Make a directory. */
int
mkdir(const char *path, mode_t mode)
{
    return (int)__bsd_call(__BSD_SYS_mkdir, path, mode, 0);
}

/* Change the name of a file. */
int
rename(const char *from, const char *to)
{
    return (int)__bsd_call(__BSD_SYS_rename, from, to, 0);
}

/* Change the current directory. */
int
chdir(const char *path)
{
    return (int)__bsd_call(__BSD_SYS_chdir, path, 0, 0);
}

/* Examine the access permissions of a file. */
int
access(const char *path, int mode)
{
    return (int)__bsd_call(__BSD_SYS_access, path, mode, 0);
}

/* Return the process ID. */
pid_t
getpid(void)
{
    return (pid_t)__bsd_call(__BSD_SYS_getpid, 0, 0, 0);
}

/* Send a signal to a process or a process group. The signal numbers of
 * picolibc are the BSD numbers. */
int
kill(pid_t pid, int sig)
{
    return (int)__bsd_call(__BSD_SYS_kill, pid, sig, 0);
}

/* Get the time of day in the kernel form for this release, and change it to struct timeval. */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
#if defined(__OpenBSD__) || defined(__FreeBSD__)
    /* OpenBSD 5.5 and later and FreeBSD/powerpc 12 and later on a 32-bit
     * CPU: a 64-bit time_t, then a long. */
#ifdef __OpenBSD__
    if (__obsd_era >= 2) {
#else
    if (__FBSD_TIME64) {
#endif
        struct {
            int64_t sec;
            long    usec;
        } t64;
        if (__bsd_call(__BSD_SYS_gettimeofday, &t64, 0, 0) < 0)
            return -1;
        if (tv) {
            tv->tv_sec = (time_t)t64.sec;
            tv->tv_usec = t64.usec;
        }
        return 0;
    }
#endif
    /* The older struct timeval: two longs. On NetBSD this is the call of
     * NetBSD 1.5 to 4.0, which later releases keep under COMPAT_50. */
    struct {
        long sec;
        long usec;
    } t;
    if (__bsd_call(__BSD_SYS_gettimeofday, &t, 0, 0) < 0)
        return -1;
    if (tv) {
        tv->tv_sec = t.sec;
        tv->tv_usec = t.usec;
    }
    return 0;
}

/* Stop the process with the exit status. */
void
_exit(int status)
{
    for (;;)
        __bsd_call(__BSD_SYS_exit, status, 0, 0);
}

/* The heap grows from the end of the bss with break(). */
extern char  _end[];
static char *cur_brk;

/* Move the end of the heap with the break call. */
void *
sbrk(ptrdiff_t incr)
{
    if (!cur_brk)
        cur_brk = (char *)(((uintptr_t)_end + 15) & ~(uintptr_t)15);
    char *old = cur_brk;
    if (incr && __bsd_call(__BSD_SYS_break, old + incr, 0, 0) < 0) {
        errno = ENOMEM;
        return (void *)-1;
    }
    cur_brk = old + incr;
    return old;
}
