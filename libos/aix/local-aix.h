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
 * Kernel calls for static programs on 32-bit AIX.
 *
 * AIX has no fixed system call numbers. The kernel exports its calls by
 * name from /unix, the way /lib/syscalls.exp lists them, and the system
 * loader binds a program's imports to them when it starts. So these are
 * ordinary external functions: the linker (xcoff-ld, given the SDK's
 * unix.exp import list) makes the glue code that calls them through their
 * function descriptors.
 *
 * Calls whose kernel name is the POSIX name (close, unlink, rename, mkdir,
 * rmdir, chdir, kill, _exit) are not defined here at all: a program's
 * reference to them binds straight to the kernel, as with AIX's own libc,
 * and the kernel sets errno. The others are wrappers around kernel calls
 * with other names.
 *
 * The names were checked against the syscalls.exp (later syscalls.imp) of
 * AIX 3.2.5, 4.1, 4.2, 4.3, 5.1, 5.2, 5.3 and 7.2. Those used here are in every
 * one of them, except three that changed between releases: getpid
 * (_getpid from 5.1), gettimer (appgettimer from 5.1) and open (openx up
 * to 5.3, kopen in 7.2). Their wrappers are built once for each group of releases, with
 * __AIX_RELEASE set to 4, 5 or 7, into the release's libaix.a, next to
 * its unix.exp; clang picks the directory from the target's AIX version.
 */

#ifndef _LOCAL_AIX_H_
#define _LOCAL_AIX_H_

#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

struct __aix_iovec {
    void         *iov_base;
    unsigned long iov_len;
};

long kreadv(int fd, const struct __aix_iovec *iov, int n, long ext);
long kwritev(int fd, const struct __aix_iovec *iov, int n, long ext);
int  kioctl(int fd, int req, void *arg, void *ext);
int  accessx(const char *path, int mode, int who);

/* The kernel's lseek, with a 32-bit offset. picolibc's lseek, which takes
   a 64-bit off_t, is __aix_lseek (see <sys/unistd.h>). */
long __aix_kernel_lseek(int fd, long off, int whence) __asm__("lseek");

/* accessx's who: the real user and group, as access() checks. */
#define __AIX_ACC_INVOKER 0x01

/* The 32-bit kernel's struct stat, which statx and fstatx fill in. */
struct __aix_stat {
    uint32_t st_dev;
    uint32_t st_ino;
    uint32_t st_mode;
    int16_t  st_nlink;
    uint16_t st_flag;
    uint32_t st_uid;
    uint32_t st_gid;
    uint32_t st_rdev;
    int32_t  st_size;
    int32_t  st_atime_sec, st_atime_nsec;
    int32_t  st_mtime_sec, st_mtime_nsec;
    int32_t  st_ctime_sec, st_ctime_nsec;
    uint32_t st_blksize;
    uint32_t st_blocks;
    int32_t  st_vfstype;
    uint32_t st_vfs;
    uint32_t st_type;
    uint32_t st_gen;
    uint32_t st_reserved[9];
};

_Static_assert(sizeof(struct __aix_stat) == 116, "AIX struct stat is 116 bytes");

#define __AIX_STX_NORMAL 0
/* statx command bit: do not follow a symbolic link at the end. */
#define __AIX_STX_LINK 1

int statx(const char *path, struct __aix_stat *buf, int len, int cmd);
int fstatx(int fd, struct __aix_stat *buf, int len, int cmd);

struct stat;
void __aix_stat_convert(const struct __aix_stat *a, struct stat *st);

/* gettimer(TIMEOFDAY, ...) (appgettimer from AIX 5.1) reads the time of
   day in seconds and nanoseconds. */
struct __aix_timestruc {
    uint32_t tv_sec;
    int32_t  tv_nsec;
};

#define __AIX_TIMEOFDAY 9

#ifdef __AIX_RELEASE
/* Up to 4.3, the kernel's getpid is the POSIX one, and getpid.c is
   empty: a program's getpid binds to the kernel. */
#if __AIX_RELEASE >= 5
int __aix_gettimer(int timer, struct __aix_timestruc *value) __asm__("appgettimer");
int __aix_getpid(void) __asm__("_getpid");
#else
int __aix_gettimer(int timer, struct __aix_timestruc *value) __asm__("gettimer");
#endif
/* The kernel's open takes AIX's flags, so open.c translates picolibc's and
   calls it by another of its names: openx (path, flags, mode, extension)
   up to 5.3, kopen in 7. */
#if __AIX_RELEASE >= 7
int __aix_kopen(const char *path, int flags, int mode) __asm__("kopen");
#define __aix_open(path, flags, mode) __aix_kopen(path, flags, mode)
#else
int __aix_openx(const char *path, int flags, int mode, int ext) __asm__("openx");
#define __aix_open(path, flags, mode) __aix_openx(path, flags, mode, 0)
#endif
#endif /* __AIX_RELEASE */

/*
 * The kernel stores the AIX error number of a failed call in its errno,
 * which /unix exports as data at a fixed address in every process (the
 * first entries of syscalls.exp) and the program imports. error.c's
 * __errno maps it to picolibc's numbering when errno is next read or
 * written. __aix_call clears it before the call
 * so a failure with no number can be given EIO.
 */
extern volatile int __aix_kernel_errno __asm__("errno");
long                __aix_result(long r);

#define __aix_call(expr)            \
    ({                              \
        __aix_kernel_errno = 0;     \
        __aix_result((long)(expr)); \
    })

#endif /* _LOCAL_AIX_H_ */
