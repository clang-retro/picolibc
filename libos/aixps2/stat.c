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
#include "../unix/sysv386.h"
#include <sys/statvfs.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * The start of AIX PS/2's struct stat (<sys/stat.h>), up to st_spare4:
 * the STATSIZE bytes that its libc asks statx and fstatx for.
 */
struct aixps2_stat {
    uint32_t st_dev;
    int32_t  st_ino;
    uint32_t st_mode;
    int16_t  st_nlink;
    uint16_t st_spare0;
    uint32_t st_uid;
    uint32_t st_gid;
    uint32_t st_rdev;
    int32_t  st_size;
    int32_t  s_atime;
    uint32_t st_spare1;
    int32_t  s_mtime;
    uint32_t st_spare2;
    int32_t  s_ctime;
    uint32_t st_spare3;
    uint32_t st_blksize;
    uint32_t st_blocks;
    uint32_t st_gen;
    uint32_t st_type;
    uint32_t st_vfs;
    uint32_t st_flag;
    uint32_t st_cmtcnt;
    int32_t  st_fstore;
    uint32_t st_version;
    int16_t  st_css;
    int16_t  st_ss;
    int16_t  st_rdevsite;
    int16_t  st_spare4;
};

#define AIXPS2_STATSIZE 100
_Static_assert(sizeof(struct aixps2_stat) == AIXPS2_STATSIZE, "STATSIZE is 100 bytes");

/* statx's last argument: 0 follows a symbolic link, 1 doesn't (lstat). */
#define AIXPS2_STX_NORMAL 0
#define AIXPS2_STX_LINK   1

static int
aixps2_stat(long call, long arg, long cmd, struct stat *st)
{
    struct aixps2_stat s;
    if (__aixps2_call4(call, arg, &s, AIXPS2_STATSIZE, cmd) < 0)
        return -1;
    memset(st, 0, sizeof(*st));
    st->st_dev = s.st_dev;
    st->st_ino = (uint32_t)s.st_ino;
    st->st_mode = s.st_mode;
    st->st_nlink = (uint16_t)s.st_nlink;
    st->st_uid = s.st_uid;
    st->st_gid = s.st_gid;
    st->st_rdev = s.st_rdev;
    st->st_size = s.st_size;
    st->st_atime = (time_t)(uint32_t)s.s_atime;
    st->st_mtime = (time_t)(uint32_t)s.s_mtime;
    st->st_ctime = (time_t)(uint32_t)s.s_ctime;
    st->st_blksize = s.st_blksize ? s.st_blksize : 512;
    st->st_blocks = s.st_blocks;
    return 0;
}

int
stat(const char * restrict path, struct stat * restrict st)
{
    return aixps2_stat(__AIXPS2_SYS_statx, (long)path, AIXPS2_STX_NORMAL, st);
}

int
lstat(const char * restrict path, struct stat * restrict st)
{
    return aixps2_stat(__AIXPS2_SYS_statx, (long)path, AIXPS2_STX_LINK, st);
}

int
fstat(int fd, struct stat *st)
{
    return aixps2_stat(__AIXPS2_SYS_fstatx, fd, AIXPS2_STX_NORMAL, st);
}

int
isatty(int fd)
{
    char termio[32];
    if (__aixps2_call(__AIXPS2_SYS_ioctl, fd, __AIXPS2_TCGETA, termio) < 0) {
        errno = ENOTTY;
        return 0;
    }
    return 1;
}

/* Gets the status of the file system that holds path (System V statfs). */
int
statvfs(const char * restrict path, struct statvfs * restrict st)
{
    return __sysv_statfs(35, (long)path, st);
}

/* Gets the status of the file system that holds the open file fd. */
int
fstatvfs(int fd, struct statvfs *st)
{
    return __sysv_statfs(38, fd, st);
}
