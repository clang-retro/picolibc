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
 * Writes n bytes to path fd with I$Write. Returns the count written, or -1
 * with errno set.
 */
static ssize_t
write_raw(int fd, const char *s, size_t n)
{
    struct __os9_regs r = { .d0 = fd, .d1 = n, .a0 = (void *)s };
    int               err = __OS9_CALL(I_Write, r);
    if (err)
        return __os9_error(err);
    return (ssize_t)r.d1;
}

/*
 * Writes to a terminal. OS-9 ends lines with a carriage return, so each \n
 * is written as \r; the terminal adds the line feed. Returns the count of
 * bytes of s written.
 */
static ssize_t
write_tty(int fd, const char *s, size_t n)
{
    char   buf[128];
    size_t done = 0;

    while (done < n) {
        size_t k = 0;
        while (done + k < n && k < sizeof(buf)) {
            char c = s[done + k];
            buf[k++] = c == '\n' ? '\r' : c;
        }
        ssize_t w = write_raw(fd, buf, k);
        if (w < 0)
            return done ? (ssize_t)done : -1;
        done += w;
        if ((size_t)w < k)
            break;
    }
    return done;
}

/*
 * Writes count bytes to fd. Files opened with O_APPEND are written at
 * their end.
 */
ssize_t
write(int fd, const void *buf, size_t count)
{
    int f = __os9_fd(fd);
    if (f < 0)
        return -1;
    if (count > 0x7fffffff)
        count = 0x7fffffff;
    if (f & __OS9_FD_TTY)
        return write_tty(fd, buf, count);
    if (f & __OS9_FD_APPEND) {
        off_t size = __os9_file_size(fd);
        if (size >= 0) {
            struct __os9_regs r = { .d0 = fd, .d1 = size };
            __OS9_CALL(I_Seek, r);
        }
    }
    return write_raw(fd, buf, count);
}
