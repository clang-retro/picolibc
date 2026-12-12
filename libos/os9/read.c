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
 * Reads up to count bytes from fd. A terminal is read a line at a time
 * with I$ReadLn, which edits and echoes the line; its carriage returns
 * become \n. End of file is a read of 0 bytes.
 */
ssize_t
read(int fd, void *buf, size_t count)
{
    int f = __os9_fd(fd);
    if (f < 0)
        return -1;
    if (count == 0)
        return 0;
    if (count > 0x7fffffff)
        count = 0x7fffffff;
    struct __os9_regs r = { .d0 = fd, .d1 = count, .a0 = buf };
    int               err = (f & __OS9_FD_TTY) ? __OS9_CALL(I_ReadLn, r) : __OS9_CALL(I_Read, r);
    if (err == E_EOF)
        return 0;
    if (err)
        return __os9_error(err);
    ssize_t n = (ssize_t)r.d1;
    if (f & __OS9_FD_TTY) {
        char *p = buf;
        for (ssize_t i = 0; i < n; i++)
            if (p[i] == '\r')
                p[i] = '\n';
    }
    return n;
}
