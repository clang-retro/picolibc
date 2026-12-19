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

#include "local-msdos.h"
#include <unistd.h>

off_t
lseek(int fd, off_t offset, int whence)
{
    if (__MSDOS_FDOPS_FD(fd)) {
        errno = ESPIPE;
        return -1;
    }
    if (whence < 0 || whence > 2 || offset > 0x7fffffffL || offset < -0x80000000LL) {
        errno = EINVAL;
        return -1;
    }
    uint32_t            o = (uint32_t)offset;
    struct __msdos_regs r = {
        .ax = 0x4200 | whence, .bx = (uint16_t)fd, .cx = (uint16_t)(o >> 16), .dx = (uint16_t)o
    };
    if (__msdos_int21(&r))
        return __msdos_error(r.ax);
    /* A text file can be read again after its Ctrl-Z once moved. */
    __msdos_set_fdflags(fd, __msdos_fdflags(fd) & ~__MSDOS_FD_EOF);
    return ((uint32_t)(r.dx & 0xffff) << 16) | (r.ax & 0xffff);
}
