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

/* <float.h> of the C library for DOS and 16-bit Windows: the x87 control
 * functions of the DOS compilers. The compiler's <float.h> includes this
 * file and defines the FLT_, DBL_ and LDBL_ macros itself.
 *
 * These functions use the x87 (8087 or later) when the computer has one.
 * Without an x87 they keep a control word and a status word in memory.
 * The compiler does floating point in software, which these settings do
 * not change: they are for x87 code in assembly. */

#ifndef _I86_FLOAT_H_
#define _I86_FLOAT_H_

#include <sys/cdefs.h>

_BEGIN_STD_C

/* The control word: exception masks, infinity, rounding and precision. */
#define _MCW_EM         0x003f
#define _EM_INVALID     0x0001
#define _EM_DENORMAL    0x0002
#define _EM_ZERODIVIDE  0x0004
#define _EM_OVERFLOW    0x0008
#define _EM_UNDERFLOW   0x0010
#define _EM_INEXACT     0x0020
#define _MCW_IC         0x1000
#define _IC_AFFINE      0x1000
#define _IC_PROJECTIVE  0x0000
#define _MCW_RC         0x0c00
#define _RC_CHOP        0x0c00
#define _RC_UP          0x0800
#define _RC_DOWN        0x0400
#define _RC_NEAR        0x0000
#define _MCW_PC         0x0300
#define _PC_24          0x0000
#define _PC_53          0x0200
#define _PC_64          0x0300
#define CW_DEFAULT      (_IC_AFFINE | _RC_NEAR | _PC_64 | _EM_DENORMAL | _EM_UNDERFLOW | _EM_INEXACT)

/* The status word: the exceptions that occurred. */
#define _SW_INVALID     0x0001
#define _SW_DENORMAL    0x0002
#define _SW_ZERODIVIDE  0x0004
#define _SW_OVERFLOW    0x0008
#define _SW_UNDERFLOW   0x0010
#define _SW_INEXACT     0x0020

/* Set the bits of __mask in the control word to those of __new. Return
 * the control word after the change. */
unsigned int _control87(unsigned int __new, unsigned int __mask);
/* Return the status word, and clear it. */
unsigned int _clear87(void);
/* Return the status word. */
unsigned int _status87(void);
/* Reset the x87 and set the control word to CW_DEFAULT. */
void         _fpreset(void);

_END_STD_C

#endif /* _I86_FLOAT_H_ */
