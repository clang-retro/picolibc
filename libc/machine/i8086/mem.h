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

/* <mem.h> of Turbo C and Borland C++: memory blocks. */

#ifndef _MEM_H_
#define _MEM_H_

#include <sys/cdefs.h>
#include <string.h>

_BEGIN_STD_C

/* Compare __n bytes of __a and __b. Upper and lower case letters are
 * equal. */
static __inline__ int
memicmp(const void *__a, const void *__b, size_t __n)
{
    return _fmemicmp(__a, __b, __n);
}

/* Copy __n bytes from __srcseg:__srcoff to __dstseg:__dstoff. */
static __inline__ void
movedata(unsigned __srcseg, unsigned __srcoff, unsigned __dstseg, unsigned __dstoff, size_t __n)
{
    _fmemmove(
        (void __far *)(((unsigned long)(unsigned short)__dstseg << 16) | (unsigned short)__dstoff),
        (const void __far *)(((unsigned long)(unsigned short)__srcseg << 16)
                             | (unsigned short)__srcoff),
        __n);
}

/* Copy __length bytes from __src to __dest. The blocks can overlap. */
static __inline__ void
movmem(const void *__src, void *__dest, unsigned __length)
{
    memmove(__dest, __src, __length);
}

/* Set __length bytes at __dest to __value. */
static __inline__ void
setmem(void *__dest, unsigned __length, char __value)
{
    memset(__dest, (unsigned char)__value, __length);
}

_END_STD_C

#endif /* _MEM_H_ */
