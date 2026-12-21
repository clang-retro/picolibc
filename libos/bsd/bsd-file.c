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
 * Files, directories and STREAMS on FreeBSD, NetBSD and OpenBSD.
 */

#include "bsd-unix.h"
#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <stdarg.h>
#include <stropts.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/utime.h>
#include <unistd.h>

/* The call numbers that are different on the three BSDs. */
#if defined(__FreeBSD__)
#define SYS_lchown 254
#define SYS_poll   209
#define SYS_utimes 138
#elif defined(__NetBSD__)
#define SYS_lchown 275
#define SYS_poll   209
#define SYS_utimes 138 /* compat_50: a long time_t */
#else
#define SYS_lchown 254
#define SYS_poll   252
#define SYS_utimes (__obsd_era >= 2 ? 76 : 138)
#endif

/* The BSD fcntl lock commands with the 4.4BSD struct flock (FreeBSD
 * calls them F_OGETLK, F_OSETLK and F_OSETLKW), and the lock types. */
#define K_F_DUPFD  0
#define K_F_GETFD  1
#define K_F_SETFD  2
#define K_F_GETFL  3
#define K_F_SETFL  4
#define K_F_GETOWN 5
#define K_F_SETOWN 6
#define K_F_GETLK  7
#define K_F_SETLK  8
#define K_F_SETLKW 9
#define K_F_RDLCK  1
#define K_F_UNLCK  2
#define K_F_WRLCK  3

/* The 4.4BSD struct flock. */
struct bsd_flock {
    int64_t l_start;
    int64_t l_len;
    int32_t l_pid;
    short   l_type;
    short   l_whence;
};

/* Change a picolibc lock type to the kernel type. */
static short
lock_to_kernel(short t)
{
    return t == F_RDLCK ? K_F_RDLCK : t == F_WRLCK ? K_F_WRLCK : K_F_UNLCK;
}

/* Change a kernel lock type to the picolibc type. */
static short
lock_from_kernel(short t)
{
    return t == K_F_RDLCK ? F_RDLCK : t == K_F_WRLCK ? F_WRLCK : F_UNLCK;
}

/* Do a lock command with a translated struct flock. */
static int
bsd_lock(int fd, int kcmd, struct flock *fl)
{
    struct bsd_flock k;
    memset(&k, 0, sizeof(k));
    k.l_type = lock_to_kernel(fl->l_type);
    k.l_whence = fl->l_whence;
    k.l_start = fl->l_start;
    k.l_len = fl->l_len;
    if (bsd_call3(92, fd, kcmd, &k) < 0)
        return -1;
    if (kcmd == K_F_GETLK) {
        fl->l_type = lock_from_kernel(k.l_type);
        fl->l_whence = k.l_whence;
        fl->l_start = (off_t)k.l_start;
        fl->l_len = (off_t)k.l_len;
        fl->l_pid = (pid_t)k.l_pid;
    }
    return 0;
}

/* Do a file control command. Change the flags and the lock structures to
 * the kernel form. */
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
        return (int)bsd_call3(92, fd, K_F_DUPFD, arg);
    case F_GETFD:
        return (int)bsd_call3(92, fd, K_F_GETFD, 0);
    case F_SETFD:
        return (int)bsd_call3(92, fd, K_F_SETFD, arg);
    case F_DUPFD_CLOEXEC:
        r = (int)bsd_call3(92, fd, K_F_DUPFD, arg);
        if (r >= 0)
            bsd_call3(92, r, K_F_SETFD, FD_CLOEXEC);
        return r;
    case F_GETFL: {
        long k = bsd_call3(92, fd, K_F_GETFL, 0);
        return k < 0 ? -1 : __bsd_oflags_from_kernel(k);
    }
    case F_SETFL:
        return (int)bsd_call3(92, fd, K_F_SETFL, __bsd_oflags_to_kernel((int)arg));
    case F_GETOWN:
        return (int)bsd_call3(92, fd, K_F_GETOWN, 0);
    case F_SETOWN:
        return (int)bsd_call3(92, fd, K_F_SETOWN, arg);
    case F_GETLK:
        return bsd_lock(fd, K_F_GETLK, (struct flock *)arg);
    case F_SETLK:
        return bsd_lock(fd, K_F_SETLK, (struct flock *)arg);
    case F_SETLKW:
        return bsd_lock(fd, K_F_SETLKW, (struct flock *)arg);
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Duplicate fd to fd2. */
int
dup2(int fd, int fd2)
{
    return (int)bsd_call2(90, fd, fd2);
}

/* Change the mode of a file. */
int
chmod(const char *path, mode_t mode)
{
    return (int)bsd_call2(15, path, mode);
}

/* Change the mode of an open file. */
int
fchmod(int fd, mode_t mode)
{
    return (int)bsd_call2(124, fd, mode);
}

/* Change the owner and group of a file. */
int
chown(const char *path, uid_t uid, gid_t gid)
{
    return (int)bsd_call3(16, path, (int)uid, (int)gid);
}

/* Change the owner and group of a symbolic link. */
int
lchown(const char *path, uid_t uid, gid_t gid)
{
    return (int)bsd_call3(SYS_lchown, path, (int)uid, (int)gid);
}

/* Change the owner and group of an open file. */
int
fchown(int fd, uid_t uid, gid_t gid)
{
    return (int)bsd_call3(123, fd, (int)uid, (int)gid);
}

/* Set the file mode creation mask. Return the old mask. */
mode_t
umask(mode_t mask)
{
    return (mode_t)bsd_call1(60, mask);
}

/* Make a hard link. */
int
link(const char *from, const char *to)
{
    return (int)bsd_call2(9, from, to);
}

/* Make a symbolic link. */
int
symlink(const char *from, const char *to)
{
    return (int)bsd_call2(57, from, to);
}

/* Read the contents of a symbolic link. */
ssize_t
readlink(const char * restrict path, char * restrict buf, size_t n)
{
    return (ssize_t)bsd_call3(58, path, buf, n);
}

/* Make a special file or a FIFO. The call takes a 32-bit device number
 * (FreeBSD 12 and later keep it as freebsd11_mknod). */
int
mknod(const char *path, mode_t mode, dev_t dev)
{
    if (S_ISFIFO(mode))
        return mkfifo(path, mode & 07777);
    return (int)bsd_call3(14, path, mode, (long)dev);
}

/* Make a FIFO. */
int
mkfifo(const char *path, mode_t mode)
{
    return (int)bsd_call2(132, path, mode);
}

/* Change the current directory to an open directory. */
int
fchdir(int fd)
{
    return (int)bsd_call1(13, fd);
}

/* Change the root directory. */
int
chroot(const char *path)
{
    return (int)bsd_call1(61, path);
}

/* Write the buffers of all file systems to disk. */
void
sync(void)
{
    bsd_call0(36);
}

/* Write the data and the attributes of a file to disk. */
int
fsync(int fd)
{
    return (int)bsd_call1(95, fd);
}

/* Write the data of a file to disk. */
int
fdatasync(int fd)
{
#if defined(__FreeBSD__)
    if (FB(1101000))
        return (int)bsd_call1(550, fd);
#elif defined(__NetBSD__)
    if (NB(2, 0))
        return (int)bsd_call1(241, fd);
#endif
    return fsync(fd);
}

/* The calls with an off_t argument. The old form has a pad word before
 * the off_t: FreeBSD 6 and before (FreeBSD 7 and later keep it as
 * freebsd6_*), NetBSD, and OpenBSD 7.0 and before. */
#if defined(__FreeBSD__)
#define OFF_NEW           FB(700000)
#define SYS_truncate_new  479
#define SYS_ftruncate_new 480
#define SYS_pread_new     475
#define SYS_pwrite_new    476
#define SYS_mmap_new      477
#elif defined(__OpenBSD__)
#define OFF_NEW           (__obsd_era >= 4)
#define SYS_truncate_new  167
#define SYS_ftruncate_new 168
#define SYS_pread_new     169
#define SYS_pwrite_new    170
#define SYS_mmap_new      49
#else
#define OFF_NEW           0
#define SYS_truncate_new  0
#define SYS_ftruncate_new 0
#define SYS_pread_new     0
#define SYS_pwrite_new    0
#define SYS_mmap_new      0
#endif

/* Make call (old or new) with the words in a, then the pad word if the
 * call is the old one, then the 64-bit value off. */
static long
off_call(long old, long new, struct bsd_args *a, off_t off)
{
    if (!OFF_NEW)
        bsd_arg(a, 0);
    bsd_arg64(a, off);
    return bsd_args_call(OFF_NEW ? new : old, a);
}

/* Set the size of an open file. */
int
ftruncate(int fd, off_t len)
{
    struct bsd_args a;
    bsd_args_init(&a);
    bsd_arg(&a, fd);
    return (int)off_call(201, SYS_ftruncate_new, &a, len);
}

/* Set the size of a file. */
int
truncate(const char *path, off_t len)
{
    struct bsd_args a;
    bsd_args_init(&a);
    bsd_arg(&a, BR(path));
    return (int)off_call(200, SYS_truncate_new, &a, len);
}

/* Read from a file at an offset. */
ssize_t
pread(int fd, void *buf, size_t n, off_t off)
{
    struct bsd_args a;
    bsd_args_init(&a);
    bsd_arg(&a, fd);
    bsd_arg(&a, BR(buf));
    bsd_arg(&a, (long)n);
    return (ssize_t)off_call(173, SYS_pread_new, &a, off);
}

/* Write to a file at an offset. */
ssize_t
pwrite(int fd, const void *buf, size_t n, off_t off)
{
    struct bsd_args a;
    bsd_args_init(&a);
    bsd_arg(&a, fd);
    bsd_arg(&a, BR(buf));
    bsd_arg(&a, (long)n);
    return (ssize_t)off_call(174, SYS_pwrite_new, &a, off);
}

/* Map a file or anonymous memory (bsd-mem.c). */
void *__bsd_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);

/* Make the mmap call with kernel flags. The offset is a 64-bit argument. */
void *
__bsd_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    struct bsd_args a;
    long            r;
    bsd_args_init(&a);
    bsd_arg(&a, BR(addr));
    bsd_arg(&a, (long)len);
    bsd_arg(&a, prot);
    bsd_arg(&a, flags);
    bsd_arg(&a, fd);
    r = off_call(197, SYS_mmap_new, &a, off);
    return r == -1 ? (void *)-1 : (void *)r;
}

/* Read into several buffers. struct iovec has the kernel's layout. */
ssize_t
readv(int fd, const struct iovec *iov, int n)
{
    return (ssize_t)bsd_call3(120, fd, iov, n);
}

/* Write from several buffers. */
ssize_t
writev(int fd, const struct iovec *iov, int n)
{
    return (ssize_t)bsd_call3(121, fd, iov, n);
}

/* Control a device. */
int
ioctl(int fd, unsigned long req, void *arg)
{
    return (int)bsd_call3(54, fd, req, arg);
}

/* The poll bits that are different in the kernel. */
#define K_POLLWRNORM 0x0004
#define K_POLLRDBAND 0x0080
#define K_POLLWRBAND 0x0100

/* Change picolibc poll bits to the kernel bits. */
static short
poll_to_kernel(short e)
{
    short k = e & (POLLIN | POLLPRI | POLLOUT | POLLERR | POLLHUP | POLLNVAL | POLLRDNORM);
    if (e & POLLWRNORM)
        k |= K_POLLWRNORM;
    if (e & POLLRDBAND)
        k |= K_POLLRDBAND;
    if (e & POLLWRBAND)
        k |= K_POLLWRBAND;
    return k;
}

/* Change kernel poll bits to picolibc bits. */
static short
poll_from_kernel(short k, short asked)
{
    short e = k & (POLLIN | POLLPRI | POLLERR | POLLHUP | POLLNVAL | POLLRDNORM);
    if (k & POLLOUT) {
        /* POLLOUT and POLLWRNORM are the same bit in the kernel. */
        if (asked & POLLOUT)
            e |= POLLOUT;
        if (asked & POLLWRNORM)
            e |= POLLWRNORM;
    }
    if (k & K_POLLRDBAND)
        e |= POLLRDBAND;
    if (k & K_POLLWRBAND)
        e |= POLLWRBAND;
    return e;
}

/* Wait for events on file descriptors. */
int
poll(struct pollfd *fds, nfds_t n, int timeout)
{
    nfds_t i;
    short  asked[64];
    int    r;
    if (n > 64) {
        errno = EINVAL;
        return -1;
    }
    for (i = 0; i < n; i++) {
        asked[i] = fds[i].events;
        fds[i].events = poll_to_kernel(fds[i].events);
    }
    r = (int)bsd_call3(SYS_poll, fds, n, timeout);
    for (i = 0; i < n; i++) {
        fds[i].revents = r < 0 ? 0 : poll_from_kernel(fds[i].revents, asked[i]);
        fds[i].events = asked[i];
    }
    return r;
}

/* Set the access and modification times of a file. */
int
utimes(const char *path, const struct timeval tv[2])
{
    union bsd_time k[2];
    if (!tv)
        return (int)bsd_call2(SYS_utimes, path, NULL);
    if (BSD_TIME64) {
        bsd_time_put(&k[0], tv[0].tv_sec, tv[0].tv_usec);
        bsd_time_put(&k[1], tv[1].tv_sec, tv[1].tv_usec);
        return (int)bsd_call2(SYS_utimes, path, k);
    } else {
        long w[4] = { (long)tv[0].tv_sec, tv[0].tv_usec, (long)tv[1].tv_sec, tv[1].tv_usec };
        return (int)bsd_call2(SYS_utimes, path, w);
    }
}

/* Set the access and modification times of a file. */
int
utime(const char *path, const struct utimbuf *t)
{
    struct timeval tv[2];
    if (!t)
        return utimes(path, NULL);
    tv[0].tv_sec = t->actime;
    tv[0].tv_usec = 0;
    tv[1].tv_sec = t->modtime;
    tv[1].tv_usec = 0;
    return utimes(path, tv);
}

/* The mount flags of statvfs. */
#define K_MNT_RDONLY 0x01
#define K_MNT_NOSUID 0x08

/* The start of the kernel's struct statfs or struct statvfs. "rest" holds
 * the parts that are not used, and must be large enough for all of them:
 * NetBSD 10's statvfs has three names of 1024 bytes (3140 bytes after
 * namemax). */
#if defined(__FreeBSD__)
struct bsd_statfs {
    uint32_t version, type;
    uint64_t flags, bsize, iosize, blocks, bfree;
    int64_t  bavail;
    uint64_t files;
    int64_t  ffree;
    uint64_t sync_async[4];
    uint64_t spare[10];
    uint32_t namemax, owner;
    int32_t  fsid[2];
    char     rest[4096];
};
#elif defined(__NetBSD__)
struct bsd_statfs {
    unsigned long flag, bsize, frsize, iosize;
    uint64_t      blocks, bfree, bavail, bresvd;
    uint64_t      files, ffree, favail, fresvd;
    uint64_t      sync_async[4];
    int32_t       fsidx[2];
    unsigned long fsid, namemax;
    char          rest[4096];
};
#else
struct bsd_statfs {
    uint32_t flags, bsize, iosize;
    uint64_t blocks, bfree;
    int64_t  bavail;
    uint64_t files, ffree;
    int64_t  favail;
    uint64_t sync_async[4];
    int32_t  fsid[2];
    uint32_t namemax;
    char     rest[4096];
};
#endif

/* Make the statfs call for a path or an open file. Return -1 with ENOSYS
 * on a release that this code does not know. */
static int
bsd_statfs(const char *path, int fd, struct bsd_statfs *k)
{
    long n;
#if defined(__FreeBSD__)
    if (FB(1200031))
        n = path ? 555 : 556;
    else if (FB(500000))
        n = path ? 396 : 397;
    else
        n = 0;
    if (n)
        return (int)bsd_call2(n, path ? BR(path) : fd, k);
#elif defined(__NetBSD__)
    /* statvfs1(path, buf, ST_WAIT). */
    if (NB(10, 0))
        n = path ? 484 : 485;
    else if (NB(3, 0))
        n = path ? 357 : 358;
    else
        n = 0;
    if (n)
        return (int)bsd_call3(n, path ? BR(path) : fd, k, 1);
#else
    if (__obsd_era >= 2)
        return (int)bsd_call2(path ? 63 : 64, path ? BR(path) : fd, k);
    (void)n;
#endif
    errno = ENOSYS;
    return -1;
}

/* Fill a struct statvfs from the kernel structure. */
static void
statvfs_from_kernel(struct statvfs *s, const struct bsd_statfs *k)
{
    unsigned long flag;
    memset(s, 0, sizeof(*s));
#if defined(__FreeBSD__)
    s->f_bsize = (unsigned long)k->iosize;
    s->f_frsize = (unsigned long)k->bsize;
    s->f_bavail = k->bavail < 0 ? 0 : (fsblkcnt_t)k->bavail;
    s->f_favail = k->ffree < 0 ? 0 : (fsfilcnt_t)k->ffree;
    s->f_ffree = s->f_favail;
    s->f_fsid = (unsigned long)(uint32_t)k->fsid[0];
    flag = (unsigned long)k->flags;
#elif defined(__NetBSD__)
    s->f_bsize = k->bsize;
    s->f_frsize = k->frsize;
    s->f_bavail = (fsblkcnt_t)k->bavail;
    s->f_ffree = (fsfilcnt_t)k->ffree;
    s->f_favail = (fsfilcnt_t)k->favail;
    s->f_fsid = k->fsid;
    flag = k->flag;
#else
    s->f_bsize = k->iosize;
    s->f_frsize = k->bsize;
    s->f_bavail = k->bavail < 0 ? 0 : (fsblkcnt_t)k->bavail;
    s->f_ffree = (fsfilcnt_t)k->ffree;
    s->f_favail = k->favail < 0 ? 0 : (fsfilcnt_t)k->favail;
    s->f_fsid = (unsigned long)(uint32_t)k->fsid[0];
    flag = k->flags;
#endif
    s->f_blocks = (fsblkcnt_t)k->blocks;
    s->f_bfree = (fsblkcnt_t)k->bfree;
    s->f_files = (fsfilcnt_t)k->files;
    s->f_namemax = k->namemax;
    if (flag & K_MNT_RDONLY)
        s->f_flag |= ST_RDONLY;
    if (flag & K_MNT_NOSUID)
        s->f_flag |= ST_NOSUID;
}

/* Get the file system information of a path. */
int
statvfs(const char * restrict path, struct statvfs * restrict s)
{
    struct bsd_statfs k;
    if (bsd_statfs(path, -1, &k) < 0)
        return -1;
    statvfs_from_kernel(s, &k);
    return 0;
}

/* Get the file system information of an open file. */
int
fstatvfs(int fd, struct statvfs *s)
{
    struct bsd_statfs k;
    if (bsd_statfs(NULL, fd, &k) < 0)
        return -1;
    statvfs_from_kernel(s, &k);
    return 0;
}

/*
 * Directories. The forms of the kernel's directory entries:
 *
 *   form 0: fileno (32 bits), reclen, type, namlen (8 bits), name
 *   form 1: fileno (64 bits), offset, reclen, type, pad, namlen (16
 *           bits), pad, name (FreeBSD 12 and later)
 *   form 2: fileno (64 bits), reclen, namlen (16 bits), type, name
 *           (NetBSD 3.0 and later)
 *   form 3: fileno (64 bits), offset, reclen, type, namlen (8 bits),
 *           pad, name (OpenBSD 5.5 and later)
 */
static int
dirent_form(void)
{
#if defined(__FreeBSD__)
    return FB(1200031) ? 1 : 0;
#elif defined(__NetBSD__)
    return NB(3, 0) ? 2 : 0;
#else
    return __obsd_era >= 2 ? 3 : 0;
#endif
}

/* Read raw directory entries of the open directory fd into buf. */
ssize_t
__unix_getdents(int fd, char *buf, size_t n)
{
    long long base = 0;
#if defined(__FreeBSD__)
    return (ssize_t)bsd_call4(FB(1200031) ? 554 : 196, fd, buf, n, &base);
#elif defined(__NetBSD__)
    (void)base;
    return (ssize_t)bsd_call3(NB(3, 0) ? 390 : 272, fd, buf, n);
#else
    if (__obsd_era >= 2)
        return (ssize_t)bsd_call3(99, fd, buf, n);
    /* getdirentries: the base is a long before OpenBSD 4.9, and an off_t
     * after. The buffer holds both. */
    return (ssize_t)bsd_call4(OB(201105) ? 312 : 196, fd, buf, n, &base);
#endif
}

/* The DT_ value of picolibc's dirent.h for the BSD kernel's DT_ value t
 * (DT_FIFO 1, DT_CHR 2, DT_DIR 4, DT_BLK 6, DT_REG 8, DT_LNK 10, DT_SOCK
 * 12). The values of the two are not the same. */
static unsigned char
dt_from_bsd(unsigned char t)
{
    switch (t) {
    case 1:
        return DT_FIFO;
    case 2:
        return DT_CHR;
    case 4:
        return DT_DIR;
    case 6:
        return DT_BLK;
    case 8:
        return DT_REG;
    case 10:
        return DT_LNK;
    case 12:
        return DT_SOCK;
    default:
        return DT_UNKNOWN;
    }
}

/* Decode the raw directory entry at rec into *d. Return the size of the
 * raw entry. */
size_t
__unix_dirent(const char *rec, struct dirent *d)
{
    uint16_t    reclen, namlen;
    uint8_t     type, n8;
    uint64_t    ino64;
    uint32_t    ino32;
    const char *name;
    switch (dirent_form()) {
    case 1:
        memcpy(&ino64, rec, 8);
        memcpy(&reclen, rec + 16, 2);
        type = (uint8_t)rec[18];
        memcpy(&namlen, rec + 20, 2);
        name = rec + 24;
        break;
    case 2:
        memcpy(&ino64, rec, 8);
        memcpy(&reclen, rec + 8, 2);
        memcpy(&namlen, rec + 10, 2);
        type = (uint8_t)rec[12];
        name = rec + 13;
        break;
    case 3:
        memcpy(&ino64, rec, 8);
        memcpy(&reclen, rec + 16, 2);
        type = (uint8_t)rec[18];
        n8 = (uint8_t)rec[19];
        namlen = n8;
        name = rec + 24;
        break;
    default:
        memcpy(&ino32, rec, 4);
        ino64 = ino32;
        memcpy(&reclen, rec + 4, 2);
        type = (uint8_t)rec[6];
        n8 = (uint8_t)rec[7];
        namlen = n8;
        name = rec + 8;
        break;
    }
    if (namlen >= sizeof(d->d_name))
        namlen = sizeof(d->d_name) - 1;
    d->d_ino = (ino_t)ino64;
    d->d_type = dt_from_bsd(type);
    memcpy(d->d_name, name, namlen);
    d->d_name[namlen] = '\0';
    return reclen;
}

/* Get the path of the current directory with the kernel call, on the
 * releases that have it. */
char *
__unix_getcwd(char *buf, size_t size)
{
    long n;
#if defined(__FreeBSD__)
    n = FB(500000) ? 326 : 0;
#elif defined(__NetBSD__)
    n = NB(2, 0) ? 296 : 0;
#else
    n = __obsd_era >= 2 ? 304 : 0;
#endif
    if (!n)
        return NULL;
    if (bsd_call2(n, buf, size) < 0)
        return NULL;
    return buf[0] == '/' ? buf : NULL;
}

/*
 * The BSDs do not have STREAMS. The calls fail with ENOSYS, and
 * isastream gives 0 for each open file.
 */

/* Get the next message from a stream. */
int
getmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict flags)
{
    (void)fd;
    (void)ctl;
    (void)data;
    (void)flags;
    errno = ENOSYS;
    return -1;
}

/* Send a message on a stream. */
int
putmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int flags)
{
    (void)fd;
    (void)ctl;
    (void)data;
    (void)flags;
    errno = ENOSYS;
    return -1;
}

/* Get the next message of a band from a stream. */
int
getpmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict band,
        int * restrict flags)
{
    (void)band;
    return getmsg(fd, ctl, data, flags);
}

/* Send a message of a band on a stream. */
int
putpmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int band, int flags)
{
    (void)band;
    return putmsg(fd, ctl, data, flags);
}

/* Return 1 if fd is a stream: never on the BSDs. */
int
isastream(int fd)
{
    return fcntl(fd, F_GETFD) < 0 ? -1 : 0;
}

/* Attach a stream to a name in the file system. */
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
