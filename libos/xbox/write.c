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

#include "local-xbox.h"
#include <unistd.h>

/*
 * The console output. The Xbox has no text console, so by default the
 * output goes to DbgPrint, which a debugger or an emulator shows. A
 * program or library (such as a text console on the screen) can define
 * its own __xbox_console_write to take the output.
 */
void __attribute__((__weak__))
__xbox_console_write(const char *s, size_t n)
{
    /* DbgPrint has a buffer of 512 bytes. */
    while (n > 0) {
        int k = n > 256 ? 256 : (int)n;
        DbgPrint("%.*s", k, s);
        s += k;
        n -= k;
    }
}

ssize_t
write(int fd, const void *buf, size_t count)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    if (count > 0x7fffffff)
        count = 0x7fffffff;
    if (f->flags & __XBOX_FD_CONSOLE) {
        __xbox_console_write(buf, count);
        return (ssize_t)count;
    }
    if (f->flags & __XBOX_FD_DIR) {
        errno = EISDIR;
        return -1;
    }
    struct __xbox_io_status iosb;
    /* An offset of -1 writes at the end of the file. */
    int64_t                 end = -1;
    int64_t                *offset = (f->flags & __XBOX_FD_APPEND) ? &end : NULL;
    __xbox_status           s = NtWriteFile(f->handle, NULL, NULL, NULL, &iosb, buf, count, offset);
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    return (ssize_t)iosb.information;
}
