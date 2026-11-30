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

#include "local-nextstep.h"
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

/* The open flags of NEXTSTEP 3.3's <fcntl.h>. */
#define NX_O_NONBLOCK 0x0004
#define NX_O_APPEND   0x0008
#define NX_O_CREAT    0x0200
#define NX_O_TRUNC    0x0400
#define NX_O_EXCL     0x0800
#define NX_O_NOCTTY   0x0010

/* Open a file, with the picolibc flags turned into the 4.3BSD ones. */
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
        f |= NX_O_APPEND;
    if (flags & O_NONBLOCK)
        f |= NX_O_NONBLOCK;
    if (flags & O_CREAT)
        f |= NX_O_CREAT;
    if (flags & O_TRUNC)
        f |= NX_O_TRUNC;
    if (flags & O_EXCL)
        f |= NX_O_EXCL;
    if (flags & O_NOCTTY)
        f |= NX_O_NOCTTY;
    return (int)__nx_call(__NX_SYS_open, path, f, mode);
}

/* Close a file descriptor. */
int
close(int fd)
{
    return (int)__nx_call(__NX_SYS_close, fd, 0, 0);
}

/* Read from a file descriptor. */
ssize_t
read(int fd, void *buf, size_t n)
{
    return __nx_call(__NX_SYS_read, fd, buf, n);
}

/* Write to a file descriptor. */
ssize_t
write(int fd, const void *buf, size_t n)
{
    return __nx_call(__NX_SYS_write, fd, buf, n);
}

/* Move the file offset. NeXTSTEP's off_t is 32 bits. */
off_t
lseek(int fd, off_t off, int whence)
{
    if ((long)off != off) {
        errno = EOVERFLOW;
        return -1;
    }
    return __nx_call(__NX_SYS_lseek, fd, (long)off, whence);
}

/* Remove a file. */
int
unlink(const char *path)
{
    return (int)__nx_call(__NX_SYS_unlink, path, 0, 0);
}

/* Remove a directory. */
int
rmdir(const char *path)
{
    return (int)__nx_call(__NX_SYS_rmdir, path, 0, 0);
}

/* Make a directory. */
int
mkdir(const char *path, mode_t mode)
{
    return (int)__nx_call(__NX_SYS_mkdir, path, mode, 0);
}

/* Rename a file. */
int
rename(const char *from, const char *to)
{
    return (int)__nx_call(__NX_SYS_rename, from, to, 0);
}

/* Change the working directory. */
int
chdir(const char *path)
{
    return (int)__nx_call(__NX_SYS_chdir, path, 0, 0);
}

/* Check the access permissions of a file. */
int
access(const char *path, int mode)
{
    return (int)__nx_call(__NX_SYS_access, path, mode, 0);
}

/* Return the process ID. */
pid_t
getpid(void)
{
    return (pid_t)__nx_call(__NX_SYS_getpid, 0, 0, 0);
}

/* Turn a picolibc signal number into the 4.3BSD one. */
static int
nx_signal(int sig)
{
    switch (sig) {
    case SIGBUS:
        return 10;
    case SIGUSR1:
        return 30;
    case SIGUSR2:
        return 31;
    case SIGCHLD:
        return 20;
    case SIGSTOP:
        return 17;
    case SIGTSTP:
        return 18;
    case SIGCONT:
        return 19;
    default:
        return sig;
    }
}

/* Send a signal to a process. */
int
kill(pid_t pid, int sig)
{
    return (int)__nx_call(__NX_SYS_kill, pid, nx_signal(sig), 0);
}

/* Return the time of day. The time zone argument is ignored. */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    struct {
        long sec;
        long usec;
    } t;
    if (__nx_call(__NX_SYS_gettimeofday, &t, 0, 0) < 0)
        return -1;
    if (tv) {
        tv->tv_sec = t.sec;
        tv->tv_usec = t.usec;
    }
    return 0;
}

/* End the process. */
void
_exit(int status)
{
    for (;;)
        __nx_call(__NX_SYS_exit, status, 0, 0);
}

/*
 * The heap. Mach-O has no _end symbol, and the 4.3BSD break of a Mach-O
 * program is not always just past its last segment, so the heap is an
 * arena in the bss. Mach maps zero-fill memory only when it is touched, so
 * the unused part costs nothing. The arena is 8 MB.
 */
#define NX_HEAP_SIZE (8L * 1024 * 1024)
static char  nx_heap[NX_HEAP_SIZE] __attribute__((aligned(16)));
static char *cur_brk = nx_heap;

/* Grow or shrink the heap by incr bytes; return the old end. */
void *
sbrk(ptrdiff_t incr)
{
    char *old = cur_brk;
    if (incr > nx_heap + NX_HEAP_SIZE - old || incr < nx_heap - old) {
        errno = ENOMEM;
        return (void *)-1;
    }
    cur_brk = old + incr;
    return old;
}
