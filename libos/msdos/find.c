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

/* findfirst and findnext of <dir.h>: INT 21h functions 4Eh and 4Fh, with
 * the ffblk as the disk transfer area. The function sets the DTA back to
 * the one before, so that it does not change the DTA of other code. */

#include "local-msdos.h"
#include <dir.h>

/* Set the DTA to FFBLK, do the search call in *R, and set the DTA back.
 * Return 0, or -1 and set errno. */
static int
find(struct __msdos_regs *r, struct ffblk *ffblk)
{
    struct __msdos_regs d = { .ax = 0x2f00 };
    __msdos_int21(&d);
    uint16_t oldseg = d.es, oldoff = d.bx;
    d = (struct __msdos_regs) { .ax = 0x1a00, .dx = __MSDOS_OFF(ffblk), .ds = __MSDOS_SEG(ffblk) };
    __msdos_int21(&d);
    int      err = __msdos_int21(r);
    uint16_t code = r->ax;
    d = (struct __msdos_regs) { .ax = 0x1a00, .dx = oldoff, .ds = oldseg };
    __msdos_int21(&d);
    if (err) {
        __msdos_error(code);
        return -1;
    }
    return 0;
}

/* Find the first file that matches PATH and the attributes ATTRIB. */
int
findfirst(const char *path, struct ffblk *ffblk, int attrib)
{
    struct __msdos_regs r = {
        .ax = 0x4e00, .cx = (uint16_t)attrib, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path)
    };
    return find(&r, ffblk);
}

/* Find the next file of the search in *FFBLK. */
int
findnext(struct ffblk *ffblk)
{
    struct __msdos_regs r = { .ax = 0x4f00 };
    return find(&r, ffblk);
}
