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
#include <unistd.h>

/* Read up to count bytes from the handle, as they are. */
static ssize_t
raw_read(int fd, void *buf, size_t count)
{
    __os2_word n;
    if (count > __OS2_MAX_IO)
        count = __OS2_MAX_IO;
    __os2_ret r = DosRead((__os2_handle)fd, buf, (__os2_word)count, &n);
    if (r)
        return __os2_error(r);
    return (ssize_t)n;
}

/* Move the file position back over n bytes read ahead. */
static void
seek_back(int fd, size_t n)
{
    unsigned long pos;
    __os2_seek((__os2_handle)fd, -(long)n, SEEK_CUR, &pos);
}

/*
 * In text mode, CR LF reads as LF and Ctrl-Z ends the data. A CR is kept
 * unless an LF follows it. From a file, a Ctrl-Z ends the file: it stays
 * at the Ctrl-Z, and further reads return 0 until the program seeks. From
 * the keyboard or a pipe, a Ctrl-Z ends that read only.
 */
ssize_t
read(int fd, void *buf, size_t count)
{
    if (!__os2_is_text(fd))
        return raw_read(fd, buf, count);
    unsigned char *flags = &__os2_fd_flags[fd];
    if ((*flags & __OS2_FD_EOF) || count == 0)
        return 0;

    char  *p = buf;
    size_t n = 0;
    if (*flags & __OS2_FD_PENDING) {
        p[n++] = __os2_fd_pending[fd];
        *flags &= ~__OS2_FD_PENDING;
    }
    if (n < count) {
        ssize_t got = raw_read(fd, p + n, count - n);
        if (got < 0)
            return n ? (ssize_t)n : -1;
        n += (size_t)got;
    }
    if (n == 0)
        return 0;

    int    file = !__os2_isdev(fd);
    size_t out = 0;
    for (size_t i = 0; i < n; i++) {
        char c = p[i];
        if (c == 0x1a) {
            if (file) {
                seek_back(fd, n - i);
                *flags |= __OS2_FD_EOF;
            }
            break;
        }
        if (c == '\r') {
            if (i + 1 < n) {
                if (p[i + 1] == '\n')
                    continue;
            } else {
                /* Look at the next byte for the LF. */
                char next;
                if (raw_read(fd, &next, 1) == 1) {
                    if (next == '\n')
                        c = '\n';
                    else if (file)
                        seek_back(fd, 1);
                    else {
                        __os2_fd_pending[fd] = next;
                        *flags |= __OS2_FD_PENDING;
                    }
                }
            }
        }
        p[out++] = c;
    }
    return (ssize_t)out;
}
