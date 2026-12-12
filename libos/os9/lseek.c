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

#include "local-os9.h"
#include <unistd.h>

/*
 * Moves the file position of fd. I$Seek takes an absolute position; the
 * current position and the size come from I$GetStt.
 */
off_t
lseek(int fd, off_t offset, int whence)
{
    if (__os9_fd(fd) < 0)
        return -1;
    off_t base;
    switch (whence) {
    case SEEK_SET:
        base = 0;
        break;
    case SEEK_CUR: {
        struct __os9_regs r = { .d0 = fd, .d1 = SS_Pos };
        int               err = __OS9_CALL(I_GetStt, r);
        if (err)
            return __os9_error(err);
        base = (off_t)r.d2;
        break;
    }
    case SEEK_END:
        base = __os9_file_size(fd);
        if (base < 0)
            return -1;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    off_t pos = base + offset;
    if (pos < 0 || pos > 0x7fffffff) {
        errno = EINVAL;
        return -1;
    }
    struct __os9_regs r = { .d0 = fd, .d1 = pos };
    int               err = __OS9_CALL(I_Seek, r);
    if (err)
        return __os9_error(err);
    return pos;
}
