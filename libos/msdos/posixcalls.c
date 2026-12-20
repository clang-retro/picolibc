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
 * The other UNIX 98 calls of DOS: positioned reads and writes, the disk
 * cache, record locks, resource limits, STREAMS, and the calls that DOS
 * cannot do (they fail with the standard error).
 */

#include "local-msdos.h"
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stropts.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <ulimit.h>
#include <unistd.h>

/* Read count bytes at offset, and keep the file position. */
ssize_t
pread(int fd, void *buf, size_t count, off_t offset)
{
    off_t   pos = lseek(fd, 0, SEEK_CUR);
    ssize_t n;
    if (pos < 0 || lseek(fd, offset, SEEK_SET) < 0)
        return -1;
    n = read(fd, buf, count);
    lseek(fd, pos, SEEK_SET);
    return n;
}

/* Write count bytes at offset, and keep the file position. */
ssize_t
pwrite(int fd, const void *buf, size_t count, off_t offset)
{
    off_t   pos = lseek(fd, 0, SEEK_CUR);
    ssize_t n;
    if (pos < 0 || lseek(fd, offset, SEEK_SET) < 0)
        return -1;
    n = write(fd, buf, count);
    lseek(fd, pos, SEEK_SET);
    return n;
}

/* Write the buffers of DOS for fd to the disk: INT 21h function 68h (DOS
 * 3.3 and later). On older DOS, close a copy of the handle. */
int
fsync(int fd)
{
    if (__MSDOS_FDOPS_FD(fd) || fd < 0) {
        errno = EINVAL;
        return -1;
    }
    struct __msdos_regs r = { .ax = 0x6800, .bx = (uint16_t)fd };
    if (!__msdos_int21(&r))
        return 0;
    if (r.ax == 6) { /* invalid handle */
        errno = EBADF;
        return -1;
    }
    /* No function 68h (error 1; some emulators give other values). */
    r = (struct __msdos_regs) { .ax = 0x4500, .bx = (uint16_t)fd };
    if (__msdos_int21(&r)) {
        __msdos_error(r.ax);
        return -1;
    }
    r = (struct __msdos_regs) { .ax = 0x3e00, .bx = r.ax };
    __msdos_int21(&r);
    return 0;
}

/* Write the data of fd to the disk: the same as fsync. */
int
fdatasync(int fd)
{
    return fsync(fd);
}

/* Write all the buffers of DOS to the disk (INT 21h function 0Dh). */
void
sync(void)
{
    struct __msdos_regs r = { .ax = 0x0d00 };
    __msdos_int21(&r);
}

/* Lock or unlock len bytes from the file position of fd, with INT 21h
 * function 5Ch (SHARE must be loaded). A len of 0
 * is to the end of all files; a negative len is the bytes before the
 * position. */
int
lockf(int fd, int cmd, off_t len)
{
    off_t    pos = lseek(fd, 0, SEEK_CUR);
    uint32_t start, size;

    if (pos < 0)
        return -1;
    if (len < 0) {
        if (-len > pos) {
            errno = EINVAL;
            return -1;
        }
        pos += len;
        len = -len;
    }
    start = (uint32_t)pos;
    size = len ? (uint32_t)len : 0xffffffffUL - start;
    for (;;) {
        struct __msdos_regs r = { .ax = cmd == F_ULOCK ? 0x5c01 : 0x5c00,
                                  .bx = (uint16_t)fd,
                                  .cx = (uint16_t)(start >> 16),
                                  .dx = (uint16_t)start,
                                  .si = (uint16_t)(size >> 16),
                                  .di = (uint16_t)size };
        if (cmd != F_LOCK && cmd != F_TLOCK && cmd != F_ULOCK && cmd != F_TEST) {
            errno = EINVAL;
            return -1;
        }
        if (!__msdos_int21(&r)) {
            if (cmd == F_TEST) {
                r = (struct __msdos_regs) { .ax = 0x5c01,
                                            .bx = (uint16_t)fd,
                                            .cx = (uint16_t)(start >> 16),
                                            .dx = (uint16_t)start,
                                            .si = (uint16_t)(size >> 16),
                                            .di = (uint16_t)size };
                __msdos_int21(&r);
            }
            return 0;
        }
        /* 21h is a lock violation, 20h a sharing violation and 24h a full
         * lock table. Any other error (1 with no SHARE) tells that DOS
         * cannot lock: then no other program can open the file at the same
         * time, so the call succeeds. */
        if (r.ax != 0x20 && r.ax != 0x21 && r.ax != 0x24)
            return 0;
        if (r.ax == 0x24) {
            errno = ENOLCK;
            return -1;
        }
        if (cmd != F_LOCK) {
            errno = cmd == F_TEST ? EACCES : EAGAIN;
            return -1;
        }
        /* F_LOCK waits for the other program. */
        usleep(55000);
    }
}

/* The limits of the process. DOS has few: RLIMIT_NOFILE is the size of
 * the descriptor table; the others have no limit. */
int
getrlimit(int resource, struct rlimit *rl)
{
    if (resource < RLIMIT_CPU || resource > RLIMIT_AS) {
        errno = EINVAL;
        return -1;
    }
    rl->rlim_cur = rl->rlim_max = RLIM_INFINITY;
    if (resource == RLIMIT_NOFILE)
        rl->rlim_cur = rl->rlim_max = getdtablesize();
    return 0;
}

/* Set a limit. DOS cannot enforce limits, so only a limit that is not
 * more than the current maximum is accepted, and it has no effect. */
int
setrlimit(int resource, const struct rlimit *rl)
{
    struct rlimit cur;
    if (getrlimit(resource, &cur) < 0)
        return -1;
    if (rl->rlim_cur > rl->rlim_max || rl->rlim_max > cur.rlim_max) {
        errno = rl->rlim_cur > rl->rlim_max ? EINVAL : EPERM;
        return -1;
    }
    return 0;
}

/* The time that the process used: the time since it started, as user
 * time. There are no children. */
int
getrusage(int who, struct rusage *ru)
{
    if (who != RUSAGE_SELF && who != RUSAGE_CHILDREN) {
        errno = EINVAL;
        return -1;
    }
    memset(ru, 0, sizeof(*ru));
    if (who == RUSAGE_SELF) {
        clock_t c = clock();
        ru->ru_utime.tv_sec = (time_t)(c / CLOCKS_PER_SEC);
        ru->ru_utime.tv_usec = (suseconds_t)((c % CLOCKS_PER_SEC) * (1000000L / CLOCKS_PER_SEC));
    }
    return 0;
}

/* Tells if (which, who) names this process. */
static int
is_self(int which, id_t who)
{
    if (which != PRIO_PROCESS && which != PRIO_PGRP && which != PRIO_USER) {
        errno = EINVAL;
        return 0;
    }
    if (who != 0 && (which == PRIO_USER ? who != 0 : (pid_t)who != getpid())) {
        errno = ESRCH;
        return 0;
    }
    return 1;
}

/* The priority of the process: always 0. */
int
getpriority(int which, id_t who)
{
    if (!is_self(which, who))
        return -1;
    errno = 0;
    return 0;
}

/* Set the priority of the process. DOS runs one process, so the priority
 * has no effect. */
int
setpriority(int which, id_t who, int prio)
{
    (void)prio;
    return is_self(which, who) ? 0 : -1;
}

/* Get or set the file size limit, in 512-byte blocks. DOS has no limit,
 * apart from the 4 GiB of FAT. */
long
ulimit(int cmd, ...)
{
    va_list ap;
    long    v;
    switch (cmd) {
    case UL_GETFSIZE:
        return LONG_MAX / 512 < 0x7fffffL ? LONG_MAX / 512 : 0x7fffffL;
    case UL_SETFSIZE:
        va_start(ap, cmd);
        v = va_arg(ap, long);
        va_end(ap);
        return v;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* The name of the terminal fd: CON, the DOS console. */
int
ttyname_r(int fd, char *buf, size_t size)
{
    if (!isatty(fd))
        return errno = ENOTTY;
    if (size < 4)
        return errno = ERANGE;
    strcpy(buf, "CON");
    return 0;
}

/* The name of the terminal fd, in a static buffer. */
char *
ttyname(int fd)
{
    static char buf[4];
    int         e = ttyname_r(fd, buf, sizeof(buf));
    if (e) {
        errno = e;
        return NULL;
    }
    return buf;
}

/* DOS has no pseudo-terminals. */
char *
ptsname(int fd)
{
    (void)fd;
    errno = EINVAL;
    return NULL;
}

/* DOS has no pseudo-terminals. */
int
unlockpt(int fd)
{
    (void)fd;
    errno = EINVAL;
    return -1;
}

/* DOS has no fork, thus no vfork. */
pid_t
vfork(void)
{
    return fork();
}

/* There are no child processes. */
pid_t
wait3(int *status, int options, struct rusage *ru)
{
    (void)status;
    (void)options;
    (void)ru;
    errno = ECHILD;
    return -1;
}

/* There are no child processes. */
int
waitid(idtype_t type, id_t id, siginfo_t *info, int options)
{
    (void)type;
    (void)id;
    (void)info;
    (void)options;
    errno = ECHILD;
    return -1;
}

/* DOS has no FIFOs. */
int
mkfifo(const char *path, mode_t mode)
{
    (void)path;
    (void)mode;
    errno = ENOSYS;
    return -1;
}

/* Make a file or a directory. DOS has no FIFOs or device files. */
int
mknod(const char *path, mode_t mode, dev_t dev)
{
    (void)dev;
    if (S_ISDIR(mode))
        return mkdir(path, mode & 0777);
    if (S_ISREG(mode) || (mode & S_IFMT) == 0) {
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, mode & 0777);
        if (fd < 0)
            return -1;
        return close(fd);
    }
    errno = ENOSYS;
    return -1;
}

/* DOS cannot find the directory of a descriptor. */
int
fchdir(int fd)
{
    (void)fd;
    errno = ENOSYS;
    return -1;
}

/* DOS has one root on each drive, which cannot change. */
int
chroot(const char *path)
{
    (void)path;
    errno = ENOSYS;
    return -1;
}

/* Set the clock. Only CLOCK_REALTIME can be set: the DOS clock, to the
 * second. */
int
clock_settime(clockid_t id, const struct timespec *ts)
{
    time_t t;
    if (id != CLOCK_REALTIME || ts->tv_nsec < 0 || ts->tv_nsec >= 1000000000L) {
        errno = EINVAL;
        return -1;
    }
    t = ts->tv_sec;
    return stime(&t);
}

#ifdef __DPMI__
/* Move the end of the heap of malloc to addr. */
int
brk(void *addr)
{
    char *now = sbrk(0);
    if (now == (char *)-1)
        return -1;
    return sbrk((char *)addr - now) == (void *)-1 ? -1 : 0;
}

/* fork always fails on DOS, so the handlers never run. */
int
pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
    (void)prepare;
    (void)parent;
    (void)child;
    return 0;
}
#endif

/*
 * STREAMS. DOS has no STREAMS devices: no descriptor is a stream.
 */

/* Tells if fd is a stream: never. */
int
isastream(int fd)
{
    struct stat st;
    return fstat(fd, &st) < 0 ? -1 : 0;
}

/* Get a message from a stream. */
int
getmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict flags)
{
    (void)fd;
    (void)ctl;
    (void)data;
    (void)flags;
    errno = ENOSTR;
    return -1;
}

/* Get a message of a band from a stream. */
int
getpmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict band,
        int * restrict flags)
{
    (void)band;
    return getmsg(fd, ctl, data, flags);
}

/* Send a message on a stream. */
int
putmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int flags)
{
    (void)fd;
    (void)ctl;
    (void)data;
    (void)flags;
    errno = ENOSTR;
    return -1;
}

/* Send a message of a band on a stream. */
int
putpmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int band, int flags)
{
    (void)band;
    return putmsg(fd, ctl, data, flags);
}

/* Attach a stream to a name. */
int
fattach(int fd, const char *path)
{
    (void)fd;
    (void)path;
    errno = ENOSYS;
    return -1;
}

/* Detach a name from a stream. */
int
fdetach(const char *path)
{
    (void)path;
    errno = ENOSYS;
    return -1;
}
