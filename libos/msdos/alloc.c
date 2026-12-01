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

/* brk, coreleft and farcoreleft of <alloc.h>. */

#include "local-msdos.h"
#include <alloc.h>
#include <unistd.h>

/* Move the end of the heap of malloc to ADDR. Return 0, or -1 and set
 * errno. */
int
brk(void *addr)
{
    char *now = sbrk(0);
    if (now == (char *)-1)
        return -1;
    return sbrk((char *)addr - now) == (void *)-1 ? -1 : 0;
}

/* Return the bytes from the end of the heap of malloc to its limit. */
unsigned long
coreleft(void)
{
#ifdef __WINDOWS__
    return 0;
#else
    char *now = sbrk(0);
    if (now == (char *)-1 || now >= __msdos_heap_end)
        return 0;
    return (unsigned long)(__msdos_heap_end - now);
#endif
}

/* Return the bytes that the far heap can still get: the largest free
 * block of DOS memory (INT 21h function 48h with 0xffff paragraphs fails
 * and gives its size), and the memory that the program has but does not
 * use. With far data that is the room left in the heap of malloc; with
 * near data, the end of the program's memory block that dosmem.c can give
 * back to DOS. */
unsigned long
farcoreleft(void)
{
#ifdef __WINDOWS__
    return 0;
#else
    struct __msdos_regs r = { .ax = 0x4800, .bx = 0xffff };
    unsigned long       n = 0;
    if (__msdos_int21(&r)) {
        n = (unsigned long)r.bx << 4;
    } else {
        struct __msdos_regs f = { .ax = 0x4900, .es = r.ax };
        __msdos_int21(&f);
        n = 0xffffUL << 4;
    }
#ifndef __I86_NEAR_DATA__
    n += coreleft();
#else
    uint16_t top, low;
    __msdos_fromfar(&top, __msdos_psp, 2, 2);
#ifdef __TINY__
    low = __msdos_psp + 0x1000;
#else
    uint16_t ds;
    __asm__("movw %%ds, %0" : "=r"(ds));
    low = ds + (uint16_t)(((uint16_t)(uintptr_t)__msdos_heap_end + 15u) >> 4);
#endif
    if (top > low)
        n += (unsigned long)(top - low) << 4;
#endif
    return n;
#endif
}
