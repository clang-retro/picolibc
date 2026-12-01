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

/* The x87 control functions of <float.h>: _control87, _clear87,
 * _status87 and _fpreset. They use the x87 when there is one (see
 * __msdos_has_x87); otherwise a control word and a status word in
 * memory. */

#include "local-msdos.h"
#include "../../libc/machine/i8086/x87/float.h"

/* The x87 instructions (fp87s.S). */
unsigned        __msdos_x87_init(void);
unsigned        __msdos_x87_getcw(void);
void            __msdos_x87_setcw(unsigned cw);
unsigned        __msdos_x87_getsw(void);
void            __msdos_x87_clex(void);

/* The words when there is no x87. */
static uint16_t soft_cw = CW_DEFAULT;
static uint16_t soft_sw;

/* Return 1 when the computer has an x87. The first call resets it and
 * sets the control word to CW_DEFAULT. */
static int
has_x87(void)
{
    static int8_t has = -1;
    if (has < 0) {
        has = (__msdos_x87_init() & 0xff) == 0;
        if (has)
            __msdos_x87_setcw(CW_DEFAULT);
    }
    return has;
}

/* Set the bits of MASK in the control word to those of NEW. Return the
 * control word after the change. */
unsigned int
_control87(unsigned int new, unsigned int mask)
{
    if (!has_x87()) {
        soft_cw = (uint16_t)((soft_cw & ~mask) | (new & mask));
        return soft_cw;
    }
    unsigned cw = (__msdos_x87_getcw() & ~mask) | (new & mask);
    __msdos_x87_setcw(cw);
    return cw;
}

/* Return the status word. */
unsigned int
_status87(void)
{
    return has_x87() ? __msdos_x87_getsw() & 0x3f : soft_sw;
}

/* Return the status word, and clear it. */
unsigned int
_clear87(void)
{
    unsigned int sw = _status87();
    if (has_x87())
        __msdos_x87_clex();
    soft_sw = 0;
    return sw;
}

/* Reset the x87 and set the control word to CW_DEFAULT. */
void
_fpreset(void)
{
    soft_cw = CW_DEFAULT;
    soft_sw = 0;
    if (has_x87()) {
        __msdos_x87_init();
        __msdos_x87_setcw(CW_DEFAULT);
    }
}
