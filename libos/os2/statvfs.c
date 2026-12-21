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

#include "local-os2.h"
#include <string.h>
#include <sys/statvfs.h>

/* The size and free space of a drive (DosQFSInfo or DosQueryFSInfo, level
 * 1). The drive is the one of path, or the current drive. */
int
statvfs(const char * restrict path, struct statvfs * restrict buf)
{
    __os2_word drive = 0; /* The current drive. */
    if (path[0] && path[1] == ':') {
        char c = path[0] | 0x20;
        if (c < 'a' || c > 'z') {
            errno = ENOENT;
            return -1;
        }
        drive = (__os2_word)(c - 'a' + 1);
    }
    struct __os2_fsallocate fsa;
    __os2_ret               r = __os2_fsinfo(drive, &fsa);
    if (r)
        return __os2_error(r);
    memset(buf, 0, sizeof(*buf));
    buf->f_bsize = buf->f_frsize = fsa.sectors_per_unit * fsa.sector_bytes;
    buf->f_blocks = fsa.units;
    buf->f_bfree = buf->f_bavail = fsa.units_free;
    buf->f_namemax = 255;
    return 0;
}

/* statvfs() for the current drive: OS/2 does not tell the drive of a
 * handle. */
int
fstatvfs(int fd, struct statvfs *buf)
{
    (void)fd;
    return statvfs("", buf);
}
