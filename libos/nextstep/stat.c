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
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * The 4.3BSD struct stat of NeXTSTEP. The compiler aligns it as NeXT's cc
 * did: 2 bytes on the 68k (64 bytes in all), 4 on the i386 (68 bytes).
 */
struct nx_stat {
    int16_t  st_dev;
    uint32_t st_ino;
    uint16_t st_mode;
    int16_t  st_nlink;
    int16_t  st_uid;
    int16_t  st_gid;
    int16_t  st_rdev;
    int32_t  st_size;
    int32_t  st_atime_, st_spare1;
    int32_t  st_mtime_, st_spare2;
    int32_t  st_ctime_, st_spare3;
    int32_t  st_blksize;
    int32_t  st_blocks;
    int32_t  st_spare4[2];
};

/* Make a stat call and copy the result into picolibc's struct stat. */
static int
nx_stat(long call, long arg, struct stat *st)
{
    struct nx_stat s;
    if (__nx_call(call, arg, &s, 0) < 0)
        return -1;
    memset(st, 0, sizeof(*st));
    st->st_dev = s.st_dev;
    st->st_ino = s.st_ino;
    st->st_mode = s.st_mode;
    st->st_nlink = s.st_nlink;
    st->st_uid = (uint16_t)s.st_uid;
    st->st_gid = (uint16_t)s.st_gid;
    st->st_rdev = s.st_rdev;
    st->st_size = s.st_size;
    st->st_atime = s.st_atime_;
    st->st_mtime = s.st_mtime_;
    st->st_ctime = s.st_ctime_;
    st->st_blksize = s.st_blksize;
    st->st_blocks = s.st_blocks;
    return 0;
}

/* Get the status of a file, following symbolic links. */
int
stat(const char * restrict path, struct stat * restrict st)
{
    return nx_stat(__NX_SYS_stat, (long)path, st);
}

/* Get the status of a file, not following symbolic links. */
int
lstat(const char * restrict path, struct stat * restrict st)
{
    return nx_stat(__NX_SYS_lstat, (long)path, st);
}

/* Get the status of an open file. */
int
fstat(int fd, struct stat *st)
{
    return nx_stat(__NX_SYS_fstat, fd, st);
}

/* Return 1 when fd is a terminal: when TIOCGETP works on it. */
int
isatty(int fd)
{
    char sg[6];
    if (__nx_call(__NX_SYS_ioctl, fd, __NX_TIOCGETP, sg) < 0) {
        if (errno != EBADF)
            errno = ENOTTY;
        return 0;
    }
    return 1;
}
