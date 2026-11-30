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
#include <stdio.h>

int
rename(const char *old, const char *new)
{
    struct __msdos_regs r = { .ax = 0x5600,
                              .dx = __MSDOS_OFF(old),
                              .ds = __MSDOS_SEG(old),
                              .di = __MSDOS_OFF(new),
                              .es = __MSDOS_SEG(new) };
    if (__msdos_int21(&r)) {
        if (r.ax != 0x05 && r.ax != 0x50)
            return __msdos_error(r.ax);
        /* POSIX rename replaces an existing file; DOS refuses. */
        struct __msdos_regs u = { .ax = 0x4100, .dx = __MSDOS_OFF(new), .ds = __MSDOS_SEG(new) };
        if (__msdos_int21(&u))
            return __msdos_error(r.ax);
        r = (struct __msdos_regs) { .ax = 0x5600,
                                    .dx = __MSDOS_OFF(old),
                                    .ds = __MSDOS_SEG(old),
                                    .di = __MSDOS_OFF(new),
                                    .es = __MSDOS_SEG(new) };
        if (__msdos_int21(&r))
            return __msdos_error(r.ax);
    }
    return 0;
}
