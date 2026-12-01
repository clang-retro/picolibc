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
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__FreeBSD__)
/*
 * FreeBSD 3 to 11's struct stat (freebsd11_stat in 12 and later), with the
 * kernel's time_t: 32 bits on i386 and on PowerPC before FreeBSD 12, 64
 * bits on the 64-bit CPUs and on PowerPC from FreeBSD 12. The structure
 * ends with spare words, so only the members up to st_gen are given.
 */
#define FBSD_STAT(name, time_type)   \
    struct name {                    \
        uint32_t st_dev;             \
        uint32_t st_ino;             \
        uint16_t st_mode;            \
        uint16_t st_nlink;           \
        uint32_t st_uid;             \
        uint32_t st_gid;             \
        uint32_t st_rdev;            \
        struct {                     \
            time_type sec;           \
            long      nsec;          \
        } st_atim, st_mtim, st_ctim; \
        int64_t  st_size;            \
        int64_t  st_blocks;          \
        uint32_t st_blksize;         \
        uint32_t st_flags;           \
        uint32_t st_gen;             \
    }
FBSD_STAT(bsd_stat, int32_t);
FBSD_STAT(fbsd_stat_t64, int64_t);

/* The kernel writes all of its structure: 96 bytes on i386, 120 on the
 * 64-bit CPUs. Give it room for that. */
#define BSD_STAT_SIZE 160
#elif defined(__NetBSD__)
/* NetBSD's struct stat from 1.3 to 2.x (__stat13, which 3.0 and later
 * keep under COMPAT_30): a 32-bit time_t on all CPUs. */
struct bsd_stat {
    uint32_t st_dev;
    uint32_t st_ino;
    uint32_t st_mode;
    uint32_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    uint32_t st_rdev;
    struct {
        int32_t sec;
        long    nsec;
    } st_atim, st_mtim, st_ctim;
    int64_t  st_size;
    int64_t  st_blocks;
    uint32_t st_blksize;
    uint32_t st_flags;
    uint32_t st_gen;
};

/* 96 bytes on the 32-bit CPUs, 120 on the 64-bit ones. */
#define BSD_STAT_SIZE 160
#elif defined(__OpenBSD__)
/* OpenBSD 3.4 and 3.5's struct stat (calls 188 to 190), 96 bytes. */
struct bsd_stat {
    int32_t  st_dev;
    uint32_t st_ino;
    uint16_t st_mode;
    uint16_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    int32_t  st_rdev;
    struct {
        int32_t sec;
        long    nsec;
    } st_atim, st_mtim, st_ctim;
    int64_t  st_size;
    int64_t  st_blocks;
    uint32_t st_blksize;
    uint32_t st_flags;
    uint32_t st_gen;
    int32_t  st_lspare;
    int64_t  st_qspare[2];
};

/* OpenBSD 3.6 to 5.4's struct stat (calls 291 to 293), 112 bytes. */
struct obsd_stat36 {
    int32_t  st_dev;
    uint32_t st_ino;
    uint32_t st_mode;
    uint32_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    int32_t  st_rdev;
    int32_t  st_lspare0;
    struct {
        int32_t sec;
        long    nsec;
    } st_atim, st_mtim, st_ctim;
    int64_t  st_size;
    int64_t  st_blocks;
    uint32_t st_blksize;
    uint32_t st_flags;
    uint32_t st_gen;
    int32_t  st_lspare1;
    struct {
        int32_t sec;
        long    nsec;
    } st_birthtim;
    int64_t st_qspare[2];
};

/* OpenBSD 5.5 and later's struct stat (calls 38, 53 and 40), with a
 * 64-bit time_t and ino_t, 108 bytes. A 64-bit member in a structure is
 * aligned on 4 bytes on i386, so there is no padding. */
struct obsd_stat55 {
    uint32_t st_mode;
    int32_t  st_dev;
    uint64_t st_ino;
    uint32_t st_nlink;
    uint32_t st_uid;
    uint32_t st_gid;
    int32_t  st_rdev;
    struct {
        int64_t sec;
        long    nsec;
    } st_atim, st_mtim, st_ctim;
    int64_t  st_size;
    int64_t  st_blocks;
    int32_t  st_blksize;
    uint32_t st_flags;
    uint32_t st_gen;
    struct {
        int64_t sec;
        long    nsec;
    } st_birthtim;
};

#ifdef __i386__
_Static_assert(sizeof(struct bsd_stat) == 96, "OpenBSD 3.4 struct stat");
_Static_assert(sizeof(struct obsd_stat36) == 112, "OpenBSD 3.6 struct stat");
_Static_assert(sizeof(struct obsd_stat55) == 108, "OpenBSD 5.5 struct stat");
#endif

/* Room for the biggest of these on any CPU. */
#define BSD_STAT_SIZE 160

#endif

/* Copy the members of a BSD struct stat s to st. */
#define BSD_COPY_STAT(st, s)                      \
    do {                                          \
        memset((st), 0, sizeof(*(st)));           \
        (st)->st_dev = (s).st_dev;                \
        (st)->st_ino = (ino_t)(s).st_ino;         \
        (st)->st_mode = (s).st_mode;              \
        (st)->st_nlink = (s).st_nlink;            \
        (st)->st_uid = (s).st_uid;                \
        (st)->st_gid = (s).st_gid;                \
        (st)->st_rdev = (s).st_rdev;              \
        (st)->st_size = (off_t)(s).st_size;       \
        (st)->st_atime = (time_t)(s).st_atim.sec; \
        (st)->st_mtime = (time_t)(s).st_mtim.sec; \
        (st)->st_ctime = (time_t)(s).st_ctim.sec; \
        (st)->st_blksize = (s).st_blksize;        \
        (st)->st_blocks = (s).st_blocks;          \
    } while (0)

/* Make the stat call with argument arg, and give the result in st. */
static int
bsd_stat(long call, long arg, struct stat *st)
{
    union {
        struct bsd_stat s;
#if defined(__FreeBSD__)
        struct fbsd_stat_t64 t64;
#elif defined(__OpenBSD__)
        struct obsd_stat36 s36;
        struct obsd_stat55 s55;
#endif
        char room[BSD_STAT_SIZE];
    } u;
    if (__bsd_call(call, arg, &u, 0) < 0)
        return -1;
#if defined(__FreeBSD__)
    if (__FBSD_TIME64) {
        BSD_COPY_STAT(st, u.t64);
        return 0;
    }
#elif defined(__OpenBSD__)
    /* The newer releases have other structures. */
    if (__obsd_era >= 2) {
        BSD_COPY_STAT(st, u.s55);
        return 0;
    }
    if (__obsd_era >= 1) {
        BSD_COPY_STAT(st, u.s36);
        return 0;
    }
#endif
    BSD_COPY_STAT(st, u.s);
    return 0;
}

int
stat(const char * restrict path, struct stat * restrict st)
{
    return bsd_stat(__BSD_SYS_stat, (long)path, st);
}

int
lstat(const char * restrict path, struct stat * restrict st)
{
    return bsd_stat(__BSD_SYS_lstat, (long)path, st);
}

int
fstat(int fd, struct stat *st)
{
    return bsd_stat(__BSD_SYS_fstat, fd, st);
}

int
isatty(int fd)
{
    /* tcgetattr: struct termios is 44 bytes on the 32-bit BSDs. */
    long t[11];
    if (__bsd_call(__BSD_SYS_ioctl, fd, __BSD_TIOCGETA, t) < 0) {
        if (errno != EBADF)
            errno = ENOTTY;
        return 0;
    }
    return 1;
}
