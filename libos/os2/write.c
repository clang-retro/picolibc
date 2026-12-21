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
#include <unistd.h>

/* Write n bytes as they are. Returns 0, or -1 with errno set; *done gets
 * the bytes written. */
static int
raw_write(int fd, const char *p, size_t n, size_t *done)
{
    *done = 0;
    while (*done < n) {
        size_t     part = n - *done;
        __os2_word w;
        if (part > __OS2_MAX_IO)
            part = __OS2_MAX_IO;
        __os2_ret r = DosWrite((__os2_handle)fd, p + *done, (__os2_word)part, &w);
        if (r)
            return __os2_error(r);
        if (w == 0) {
            errno = ENOSPC;
            return -1;
        }
        *done += w;
    }
    return 0;
}

/* In text mode each LF is written as CR LF. The count returned is of the
 * caller's bytes. */
ssize_t
write(int fd, const void *buf, size_t count)
{
    const char *p = buf;
    size_t      n;
    if (fd >= 0 && fd < __OS2_MAX_FD && (__os2_fd_flags[fd] & __OS2_FD_APPEND)) {
        unsigned long pos;
        __os2_seek((__os2_handle)fd, 0L, SEEK_END, &pos);
    }
    if (count == 0)
        return 0;
    if (!__os2_is_text(fd) || !memchr(p, '\n', count)) {
        if (raw_write(fd, p, count, &n) < 0)
            return n ? (ssize_t)n : -1;
        return (ssize_t)n;
    }

    char   tmp[256];
    size_t t = 0, pending = 0, done = 0;
    for (size_t i = 0; i <= count; i++) {
        if (i == count || t + 2 > sizeof(tmp)) {
            if (t && raw_write(fd, tmp, t, &n) < 0)
                return done ? (ssize_t)done : -1;
            done += pending;
            t = pending = 0;
            if (i == count)
                break;
        }
        if (p[i] == '\n')
            tmp[t++] = '\r';
        tmp[t++] = p[i];
        pending++;
    }
    return (ssize_t)done;
}
