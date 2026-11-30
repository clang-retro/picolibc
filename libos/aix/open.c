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

#include "local-aix.h"
#include <fcntl.h>
#include <stdarg.h>

/* <fcntl.h> on AIX. */
#define AIX_O_NONBLOCK 0x00000004
#define AIX_O_APPEND   0x00000008
#define AIX_O_SYNC     0x00000010
#define AIX_O_CREAT    0x00000100
#define AIX_O_TRUNC    0x00000200
#define AIX_O_EXCL     0x00000400
#define AIX_O_NOCTTY   0x00000800

int
open(const char *path, int flags, ...)
{
    int mode = 0;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, int);
        va_end(ap);
    }
    int f = flags & O_ACCMODE;
    if (flags & O_NONBLOCK)
        f |= AIX_O_NONBLOCK;
    if (flags & O_APPEND)
        f |= AIX_O_APPEND;
    if (flags & O_SYNC)
        f |= AIX_O_SYNC;
    if (flags & O_CREAT)
        f |= AIX_O_CREAT;
    if (flags & O_TRUNC)
        f |= AIX_O_TRUNC;
    if (flags & O_EXCL)
        f |= AIX_O_EXCL;
    if (flags & O_NOCTTY)
        f |= AIX_O_NOCTTY;
    return (int)__aix_call(__aix_open(path, f, mode));
}
