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

#include "svr4.h"
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/utime.h>
#include <unistd.h>

/*
 * Files and directories on IRIX and Solaris. Solaris 11 removed the old
 * path calls, so on that release this file uses the *at calls with
 * AT_FDCWD.
 */

/* The SVR4 open flags. */
#define K_O_NDELAY   0x0004
#define K_O_APPEND   0x0008
#define K_O_SYNC     0x0010
#define K_O_DSYNC    0x0040
#define K_O_NONBLOCK 0x0080
#define K_O_CREAT    0x0100
#define K_O_TRUNC    0x0200
#define K_O_EXCL     0x0400
#define K_O_NOCTTY   0x0800

/* Change picolibc open flags to SVR4 open flags. */
long
__svr4_oflags_to_kernel(int flags)
{
    long k = flags & O_ACCMODE;
    if (flags & O_APPEND)
        k |= K_O_APPEND;
    if (flags & O_SYNC)
        k |= K_O_SYNC;
    if (flags & O_NONBLOCK)
        k |= K_O_NONBLOCK;
    if (flags & O_CREAT)
        k |= K_O_CREAT;
    if (flags & O_TRUNC)
        k |= K_O_TRUNC;
    if (flags & O_EXCL)
        k |= K_O_EXCL;
    if (flags & O_NOCTTY)
        k |= K_O_NOCTTY;
    return k;
}

/* Change SVR4 open flags to picolibc open flags. */
int
__svr4_oflags_from_kernel(long k)
{
    int flags = (int)(k & O_ACCMODE);
    if (k & K_O_APPEND)
        flags |= O_APPEND;
    if (k & (K_O_SYNC | K_O_DSYNC))
        flags |= O_SYNC;
    if (k & (K_O_NONBLOCK | K_O_NDELAY))
        flags |= O_NONBLOCK;
    if (k & K_O_NOCTTY)
        flags |= O_NOCTTY;
    return flags;
}

/* The SVR4 fcntl commands. */
#define K_F_DUPFD  0
#define K_F_GETFD  1
#define K_F_SETFD  2
#define K_F_GETFL  3
#define K_F_SETFL  4
#define K_F_SETLK  6
#define K_F_SETLKW 7
#define K_F_FREESP 11
#define K_F_GETLK  14
#define K_F_GETOWN 23
#define K_F_SETOWN 24

/* The kernel struct flock. On IRIX, off_t is 64 bits in n32. */
#if SVR4_IRIX && _MIPS_SIM == _ABIN32
typedef long long k_off_t;
#else
typedef long k_off_t;
#endif

struct svr4_flock {
    short   l_type;
    short   l_whence;
    k_off_t l_start;
    k_off_t l_len;
#if SVR4_IRIX
    long l_sysid;
#else
    int l_sysid;
#endif
    int  l_pid;
    long l_pad[4];
};

/* Do a lock command (F_GETLK, F_SETLK or F_SETLKW) with a translated
 * struct flock. The lock type values are the same. */
static int
svr4_lock(int fd, int kcmd, struct flock *fl)
{
    struct svr4_flock k;
    memset(&k, 0, sizeof(k));
    k.l_type = fl->l_type;
    k.l_whence = fl->l_whence;
    k.l_start = fl->l_start;
    k.l_len = fl->l_len;
    if (svr4_call3(SYS_fcntl, fd, kcmd, &k) < 0)
        return -1;
    if (kcmd == K_F_GETLK) {
        fl->l_type = k.l_type;
        fl->l_whence = k.l_whence;
        fl->l_start = (long)k.l_start;
        fl->l_len = (long)k.l_len;
        fl->l_pid = (short)k.l_pid;
    }
    return 0;
}

/* Do a file control command. Change the commands, flags and lock
 * structures to the kernel form. */
int
fcntl(int fd, int cmd, ...)
{
    va_list ap;
    long    arg;
    int     r;

    va_start(ap, cmd);
    arg = va_arg(ap, long);
    va_end(ap);

    switch (cmd) {
    case F_DUPFD:
    case F_GETFD:
    case F_SETFD:
        return (int)svr4_call3(SYS_fcntl, fd, cmd, arg);
    case F_DUPFD_CLOEXEC:
        r = (int)svr4_call3(SYS_fcntl, fd, K_F_DUPFD, arg);
        if (r >= 0)
            svr4_call3(SYS_fcntl, r, K_F_SETFD, FD_CLOEXEC);
        return r;
    case F_GETFL: {
        long k = svr4_call3(SYS_fcntl, fd, K_F_GETFL, 0);
        return k < 0 ? -1 : __svr4_oflags_from_kernel(k);
    }
    case F_SETFL:
        return (int)svr4_call3(SYS_fcntl, fd, K_F_SETFL, __svr4_oflags_to_kernel((int)arg));
    case F_GETOWN:
        return (int)svr4_call3(SYS_fcntl, fd, K_F_GETOWN, 0);
    case F_SETOWN:
        return (int)svr4_call3(SYS_fcntl, fd, K_F_SETOWN, arg);
    case F_GETLK:
        return svr4_lock(fd, K_F_GETLK, (struct flock *)arg);
    case F_SETLK:
        return svr4_lock(fd, K_F_SETLK, (struct flock *)arg);
    case F_SETLKW:
        return svr4_lock(fd, K_F_SETLKW, (struct flock *)arg);
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Duplicate fd to fd2. Close fd2 first. */
int
dup2(int fd, int fd2)
{
    if (fd2 < 0) {
        errno = EBADF;
        return -1;
    }
    if (fd == fd2)
        return (int)svr4_call3(SYS_fcntl, fd, K_F_GETFD, 0) < 0 ? -1 : fd;
    if (svr4_call3(SYS_fcntl, fd, K_F_GETFD, 0) < 0)
        return -1;
    close(fd2);
    return (int)svr4_call3(SYS_fcntl, fd, K_F_DUPFD, fd2);
}

/* Change the mode of a file. */
int
chmod(const char *path, mode_t mode)
{
    if (svr4_at())
        return (int)svr4_call4(SYS_fchmodat, SVR4_AT_FDCWD, path, mode, 0);
    return (int)svr4_call2(SYS_chmod, path, mode);
}

/* Change the mode of an open file. */
int
fchmod(int fd, mode_t mode)
{
    if (svr4_at())
        return (int)svr4_call4(SYS_fchmodat, fd, 0, mode, 0);
    return (int)svr4_call2(SYS_fchmod, fd, mode);
}

/* Change the owner and group of a file. */
int
chown(const char *path, uid_t uid, gid_t gid)
{
    if (svr4_at())
        return (int)svr4_call5(SYS_fchownat, SVR4_AT_FDCWD, path, (int)uid, (int)gid, 0);
    return (int)svr4_call3(SYS_chown, path, (int)uid, (int)gid);
}

/* Change the owner and group of a symbolic link. */
int
lchown(const char *path, uid_t uid, gid_t gid)
{
    if (svr4_at())
        return (int)svr4_call5(SYS_fchownat, SVR4_AT_FDCWD, path, (int)uid, (int)gid,
                               SVR4_AT_SYMLINK_NOFOLLOW);
    return (int)svr4_call3(SYS_lchown, path, (int)uid, (int)gid);
}

/* Change the owner and group of an open file. */
int
fchown(int fd, uid_t uid, gid_t gid)
{
    if (svr4_at())
        return (int)svr4_call5(SYS_fchownat, fd, 0, (int)uid, (int)gid, 0);
    return (int)svr4_call3(SYS_fchown, fd, (int)uid, (int)gid);
}

/* Set the file mode creation mask. Return the old mask. */
mode_t
umask(mode_t mask)
{
    return (mode_t)svr4_call1(SYS_umask, mask);
}

/* Make a hard link. */
int
link(const char *from, const char *to)
{
    if (svr4_at())
        return (int)svr4_call5(SYS_linkat, SVR4_AT_FDCWD, from, SVR4_AT_FDCWD, to, 0);
    return (int)svr4_call2(SYS_link, from, to);
}

/* Make a symbolic link. */
int
symlink(const char *from, const char *to)
{
    if (svr4_at())
        return (int)svr4_call3(SYS_symlinkat, from, SVR4_AT_FDCWD, to);
    return (int)svr4_call2(SYS_symlink, from, to);
}

/* Read the contents of a symbolic link. */
ssize_t
readlink(const char * restrict path, char * restrict buf, size_t n)
{
    if (svr4_at())
        return (ssize_t)svr4_call4(SYS_readlinkat, SVR4_AT_FDCWD, path, buf, n);
    return (ssize_t)svr4_call3(SYS_readlink, path, buf, n);
}

/* Make a special file or a FIFO. */
int
mknod(const char *path, mode_t mode, dev_t dev)
{
    if (svr4_at())
        return (int)svr4_call4(SYS_mknodat, SVR4_AT_FDCWD, path, mode, dev);
    /* xmknod version 2 takes the expanded device number. */
    return (int)svr4_call4(SYS_xmknod, 2, path, mode, dev);
}

/* Make a FIFO. */
int
mkfifo(const char *path, mode_t mode)
{
    return mknod(path, S_IFIFO | (mode & 07777), 0);
}

/* Change the current directory to an open directory. */
int
fchdir(int fd)
{
    return (int)svr4_call1(SYS_fchdir, fd);
}

/* Change the root directory. */
int
chroot(const char *path)
{
    return (int)svr4_call1(SYS_chroot, path);
}

/* Write all changed file system data to the disks. */
void
sync(void)
{
    svr4_call0(SYS_sync);
}

/* The fdsync flags of Solaris. */
#define K_FSYNC  0x10
#define K_FDSYNC 0x40

/* Write the changed data and attributes of a file to the disk. */
int
fsync(int fd)
{
#if SVR4_IRIX
    return (int)svr4_call1(SYS_irix_fsync, fd);
#else
    return (int)svr4_call2(SYS_fdsync, fd, K_FSYNC);
#endif
}

/* Write the changed data of a file to the disk. */
int
fdatasync(int fd)
{
#if SVR4_IRIX
    return (int)svr4_call1(SYS_irix_fdatasync, fd);
#else
    return (int)svr4_call2(SYS_fdsync, fd, K_FDSYNC);
#endif
}

/* Set the length of an open file. */
int
ftruncate(int fd, off_t len)
{
#if SVR4_IRIX
    /* IRIX has its own call. The length is one register, thus o32 takes
     * only lengths that fit in 32 bits. */
    if (len < 0 || (off_t)(svr4_reg_t)len != len) {
        errno = len < 0 ? EINVAL : EFBIG;
        return -1;
    }
    return (int)svr4_syscall6(SYS_irix_ftruncate, R(fd), (svr4_reg_t)len, 0, 0, 0, 0, NULL);
#else
    struct svr4_flock k;
    if (len < 0) {
        errno = EINVAL;
        return -1;
    }
    /* F_FREESP frees the space from l_start to the end of the file, and
     * makes the file longer if l_start is after its end. */
    memset(&k, 0, sizeof(k));
    k.l_whence = SEEK_SET;
    k.l_start = (k_off_t)len;
    k.l_len = 0;
    return (int)svr4_call3(SYS_fcntl, fd, K_F_FREESP, &k);
#endif
}

/* Set the length of a file. */
int
truncate(const char *path, off_t len)
{
    int fd = open(path, O_WRONLY);
    int r;
    if (fd < 0)
        return -1;
    r = ftruncate(fd, len);
    if (r < 0) {
        int e = errno;
        close(fd);
        errno = e;
        return -1;
    }
    return close(fd);
}

/* Do pread (n = 0) or pwrite (n = 1). */
static ssize_t
svr4_pio(int w, int fd, void *buf, size_t n, off_t off)
{
#if SVR4_IRIX
    long call = w ? SYS_irix_pwrite : SYS_irix_pread;
#if _MIPS_SIM == _ABIO32
    /* A 64-bit argument goes in an even pair of argument words. */
    return (ssize_t)svr4_call6(call, fd, buf, n, 0, (long)((long long)off >> 32), (long)off);
#else
    return (ssize_t)svr4_call4(call, fd, buf, n, (svr4_reg_t)off);
#endif
#else
    return (ssize_t)svr4_call4(w ? SYS_sol_pwrite : SYS_sol_pread, fd, buf, n, (long)off);
#endif
}

/* Read from a file at an offset. Do not change the file offset. */
ssize_t
pread(int fd, void *buf, size_t n, off_t off)
{
    return svr4_pio(0, fd, buf, n, off);
}

/* Write to a file at an offset. Do not change the file offset. */
ssize_t
pwrite(int fd, const void *buf, size_t n, off_t off)
{
    return svr4_pio(1, fd, (void *)buf, n, off);
}

/* Read into a list of buffers. */
ssize_t
readv(int fd, const struct iovec *iov, int n)
{
    return (ssize_t)svr4_call3(SYS_readv, fd, iov, n);
}

/* Write from a list of buffers. */
ssize_t
writev(int fd, const struct iovec *iov, int n)
{
    return (ssize_t)svr4_call3(SYS_writev, fd, iov, n);
}

/* Do a device control request. */
int
ioctl(int fd, unsigned long req, void *arg)
{
    return (int)svr4_call3(SYS_ioctl, fd, req, arg);
}

/* The SVR4 poll bits differ from picolibc's for the band bits. */
static short
poll_to_kernel(short e)
{
    short k
        = e & (POLLIN | POLLPRI | POLLOUT | POLLERR | POLLHUP | POLLNVAL | POLLRDNORM | POLLRDBAND);
    if (e & POLLWRNORM)
        k |= POLLOUT;
    if (e & POLLWRBAND)
        k |= 0x100;
    return k;
}

/* Change SVR4 poll bits to picolibc poll bits. */
static short
poll_from_kernel(short k, short want)
{
    short e
        = k & (POLLIN | POLLPRI | POLLOUT | POLLERR | POLLHUP | POLLNVAL | POLLRDNORM | POLLRDBAND);
    if ((k & POLLOUT) && (want & POLLWRNORM))
        e |= POLLWRNORM;
    if ((k & POLLOUT) && !(want & POLLOUT))
        e &= ~POLLOUT;
    if (k & 0x100)
        e |= POLLWRBAND;
    return e;
}

/* Wait for events on file descriptors. */
int
poll(struct pollfd fds[], nfds_t n, int timeout)
{
    nfds_t i;
    long   r;

    for (i = 0; i < n; i++)
        fds[i].events = poll_to_kernel(fds[i].events);
#if SVR4_SOLARIS
    /* Solaris 11 removed poll; pollsys takes a timespec. */
    if (svr4_minor() >= 10) {
        struct {
            long sec, nsec;
        } ts, *tp = NULL;
        if (timeout >= 0) {
            ts.sec = timeout / 1000;
            ts.nsec = (timeout % 1000) * 1000000L;
            tp = &ts;
        }
        r = svr4_call4(SYS_sol_pollsys, fds, n, tp, 0);
        if (r < 0 && errno == ENOSYS)
            r = svr4_call3(SYS_poll, fds, n, timeout);
    } else
#endif
        r = svr4_call3(SYS_poll, fds, n, timeout);
    for (i = 0; i < n; i++) {
        short want = fds[i].events;
        fds[i].events = poll_from_kernel(want, want);
        fds[i].revents = poll_from_kernel(fds[i].revents, want);
    }
    return (int)r;
}

/* Set the access and change times of path, in seconds and nanoseconds. A
 * NULL times uses the current time. */
static int
svr4_utime(const char *path, const long times[4])
{
    if (svr4_at()) {
        /* utimesys(1, dirfd, path, timespec[2], flags) is utimensat. */
        return (int)svr4_call5(SYS_utimesys, 1, SVR4_AT_FDCWD, path, times, 0);
    }
    if (times) {
        long k[2] = { times[0], times[2] };
        return (int)svr4_call2(SYS_utime, path, k);
    }
    return (int)svr4_call2(SYS_utime, path, 0);
}

/* Set the access and modification times of a file, in seconds. */
int
utime(const char *path, const struct utimbuf *t)
{
    long k[4];
    if (!t)
        return svr4_utime(path, NULL);
    k[0] = (long)t->actime;
    k[1] = 0;
    k[2] = (long)t->modtime;
    k[3] = 0;
    return svr4_utime(path, k);
}

/* Set the access and modification times of a file, in microseconds. */
int
utimes(const char *path, const struct timeval tv[2])
{
    long k[4];
    if (!tv)
        return svr4_utime(path, NULL);
    k[0] = (long)tv[0].tv_sec;
    k[1] = (long)tv[0].tv_usec * 1000;
    k[2] = (long)tv[1].tv_sec;
    k[3] = (long)tv[1].tv_usec * 1000;
    return svr4_utime(path, k);
}

/* The kernel struct statvfs. IRIX uses statvfs64 with 64-bit counts. */
#if SVR4_IRIX
typedef unsigned long long k_fsblk_t;
#else
typedef unsigned long k_fsblk_t;
#endif

struct svr4_statvfs {
    unsigned long f_bsize;
    unsigned long f_frsize;
    k_fsblk_t     f_blocks;
    k_fsblk_t     f_bfree;
    k_fsblk_t     f_bavail;
    k_fsblk_t     f_files;
    k_fsblk_t     f_ffree;
    k_fsblk_t     f_favail;
    unsigned long f_fsid;
    char          f_basetype[16];
    unsigned long f_flag;
    unsigned long f_namemax;
    char          f_fstr[32];
    unsigned long f_filler[16];
};

/* Copy a kernel struct statvfs to picolibc's. */
static void
statvfs_from_kernel(struct statvfs *s, const struct svr4_statvfs *k)
{
    s->f_bsize = k->f_bsize;
    s->f_frsize = k->f_frsize;
    s->f_blocks = k->f_blocks;
    s->f_bfree = k->f_bfree;
    s->f_bavail = k->f_bavail;
    s->f_files = k->f_files;
    s->f_ffree = k->f_ffree;
    s->f_favail = k->f_favail;
    s->f_fsid = k->f_fsid;
    s->f_flag = k->f_flag;
    s->f_namemax = k->f_namemax;
}

/* Get the file system data for a path. */
int
statvfs(const char * restrict path, struct statvfs * restrict s)
{
    struct svr4_statvfs k;
    if (svr4_call2(SYS_statvfs, path, &k) < 0)
        return -1;
    statvfs_from_kernel(s, &k);
    return 0;
}

/* Get the file system data for an open file. */
int
fstatvfs(int fd, struct statvfs *s)
{
    struct svr4_statvfs k;
    if (svr4_call2(SYS_fstatvfs, fd, &k) < 0)
        return -1;
    statvfs_from_kernel(s, &k);
    return 0;
}

/* Directory entries. Solaris gives struct dirent (32-bit d_ino and
 * d_off), IRIX getdents64 gives struct dirent64 (64-bit values). */
ssize_t
__unix_getdents(int fd, char *buf, size_t n)
{
    return (ssize_t)svr4_call3(SYS_getdents, fd, buf, n);
}

/* Decode the raw directory entry at rec into *d. Return the size of the
 * raw entry. */
size_t
__unix_dirent(const char *rec, struct dirent *d)
{
    unsigned short reclen;
    const char    *name;
#if SVR4_IRIX
    uint64_t ino;
    memcpy(&ino, rec, 8);
    memcpy(&reclen, rec + 16, 2);
    name = rec + 18;
#else
    uint32_t ino;
    memcpy(&ino, rec, 4);
    memcpy(&reclen, rec + 8, 2);
    name = rec + 10;
#endif
    d->d_ino = (ino_t)ino;
    d->d_type = DT_UNKNOWN;
    strncpy(d->d_name, name, sizeof(d->d_name) - 1);
    d->d_name[sizeof(d->d_name) - 1] = '\0';
    return reclen;
}

/* Get the path of the current directory with the kernel call. */
#if SVR4_SOLARIS
char *
__unix_getcwd(char *buf, size_t size)
{
    return svr4_call2(SYS_sol_getcwd, buf, size) < 0 ? NULL : buf;
}
#endif
