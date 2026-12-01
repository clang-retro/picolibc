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

/* stackavail of Microsoft C: the bytes of stack below the stack pointer
 * that the program has not used yet. */

#include "local-msdos.h"
#include <malloc.h>

#if !defined(__TINY__) && !defined(__WINDOWS__)
/* The lowest address of the stack of a .EXE program (crt0.S). */
extern char __msdos_stack_low[];
#endif

/* Return the bytes between the stack pointer and the lowest address of the
 * stack. */
size_t
stackavail(void)
{
    uint16_t sp, low;
    __asm__ volatile("movw %%sp, %0" : "=r"(sp));
#if defined(__WINDOWS__)
    /* Windows keeps the lowest address of the stack at DGROUP:0Ah. */
    low = *(uint16_t __near *)0x0a;
#elif defined(__TINY__)
    /* The heap of a .COM program ends where the stack can go. */
    low = (uint16_t)(uintptr_t)__msdos_heap_end;
#else
    low = (uint16_t)(uint32_t)(void __far *)__msdos_stack_low;
#endif
    return sp > low ? (size_t)(sp - low) : 0;
}
