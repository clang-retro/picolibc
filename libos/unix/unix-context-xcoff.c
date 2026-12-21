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

/*
 * The context switch of the user-level threads and of <ucontext.h> for
 * 32-bit PowerPC in XCOFF (AIX). unix-context.S has the same code for
 * ELF; the XCOFF assembler of clang takes it here as the inline assembly
 * of naked functions, as libc/machine/powerpc/setjmp-xcoff.c does. The
 * layout of mcontext_t is that of context.h: r1, lr, cr, r2 (the TOC),
 * r13 to r31 at 8-byte steps, then f14 to f31 and the FPSCR at CTX_FP.
 *
 * A function pointer on AIX is the address of a descriptor (the code
 * address, then the TOC). makecontext puts the code address of
 * __unix_ctx_start in CTX_PC, and the descriptor of __unix_ctx_main in
 * r30, which __unix_ctx_start calls with ucp (r31) as its argument.
 */

#define _DEFAULT_SOURCE
#include "context.h"
#include <ucontext.h>

/* Saves r1, lr, cr, r2, r13 to r31, f14 to f31 and the FPSCR at r3. */
#define SAVE_PPC          \
    "stw 1, 0(3)\n\t"     \
    "mflr 0\n\t"          \
    "stw 0, 8(3)\n\t"     \
    "mfcr 0\n\t"          \
    "stw 0, 16(3)\n\t"    \
    "stw 2, 24(3)\n\t"    \
    "stw 13, 32(3)\n\t"   \
    "stw 14, 40(3)\n\t"   \
    "stw 15, 48(3)\n\t"   \
    "stw 16, 56(3)\n\t"   \
    "stw 17, 64(3)\n\t"   \
    "stw 18, 72(3)\n\t"   \
    "stw 19, 80(3)\n\t"   \
    "stw 20, 88(3)\n\t"   \
    "stw 21, 96(3)\n\t"   \
    "stw 22, 104(3)\n\t"  \
    "stw 23, 112(3)\n\t"  \
    "stw 24, 120(3)\n\t"  \
    "stw 25, 128(3)\n\t"  \
    "stw 26, 136(3)\n\t"  \
    "stw 27, 144(3)\n\t"  \
    "stw 28, 152(3)\n\t"  \
    "stw 29, 160(3)\n\t"  \
    "stw 30, 168(3)\n\t"  \
    "stw 31, 176(3)\n\t"  \
    "stfd 14, 256(3)\n\t" \
    "stfd 15, 264(3)\n\t" \
    "stfd 16, 272(3)\n\t" \
    "stfd 17, 280(3)\n\t" \
    "stfd 18, 288(3)\n\t" \
    "stfd 19, 296(3)\n\t" \
    "stfd 20, 304(3)\n\t" \
    "stfd 21, 312(3)\n\t" \
    "stfd 22, 320(3)\n\t" \
    "stfd 23, 328(3)\n\t" \
    "stfd 24, 336(3)\n\t" \
    "stfd 25, 344(3)\n\t" \
    "stfd 26, 352(3)\n\t" \
    "stfd 27, 360(3)\n\t" \
    "stfd 28, 368(3)\n\t" \
    "stfd 29, 376(3)\n\t" \
    "stfd 30, 384(3)\n\t" \
    "stfd 31, 392(3)\n\t" \
    "mffs 0\n\t"          \
    "stfd 0, 400(3)\n\t"

/* Loads the registers that SAVE_PPC saved at r3, except r1 and r3. */
#define LOAD_PPC         \
    "lwz 0, 8(3)\n\t"    \
    "mtlr 0\n\t"         \
    "lwz 0, 16(3)\n\t"   \
    "mtcrf 0xff, 0\n\t"  \
    "lwz 2, 24(3)\n\t"   \
    "lwz 13, 32(3)\n\t"  \
    "lwz 14, 40(3)\n\t"  \
    "lwz 15, 48(3)\n\t"  \
    "lwz 16, 56(3)\n\t"  \
    "lwz 17, 64(3)\n\t"  \
    "lwz 18, 72(3)\n\t"  \
    "lwz 19, 80(3)\n\t"  \
    "lwz 20, 88(3)\n\t"  \
    "lwz 21, 96(3)\n\t"  \
    "lwz 22, 104(3)\n\t" \
    "lwz 23, 112(3)\n\t" \
    "lwz 24, 120(3)\n\t" \
    "lwz 25, 128(3)\n\t" \
    "lwz 26, 136(3)\n\t" \
    "lwz 27, 144(3)\n\t" \
    "lwz 28, 152(3)\n\t" \
    "lwz 29, 160(3)\n\t" \
    "lwz 30, 168(3)\n\t" \
    "lwz 31, 176(3)\n\t" \
    "lfd 0, 400(3)\n\t"  \
    "mtfsf 0xff, 0\n\t"  \
    "lfd 14, 256(3)\n\t" \
    "lfd 15, 264(3)\n\t" \
    "lfd 16, 272(3)\n\t" \
    "lfd 17, 280(3)\n\t" \
    "lfd 18, 288(3)\n\t" \
    "lfd 19, 296(3)\n\t" \
    "lfd 20, 304(3)\n\t" \
    "lfd 21, 312(3)\n\t" \
    "lfd 22, 320(3)\n\t" \
    "lfd 23, 328(3)\n\t" \
    "lfd 24, 336(3)\n\t" \
    "lfd 25, 344(3)\n\t" \
    "lfd 26, 352(3)\n\t" \
    "lfd 27, 360(3)\n\t" \
    "lfd 28, 368(3)\n\t" \
    "lfd 29, 376(3)\n\t" \
    "lfd 30, 384(3)\n\t" \
    "lfd 31, 392(3)\n\t" \
    "lwz 1, 0(3)\n\t"

_Static_assert(CTX_FP == 256, "SAVE_PPC puts f14 at byte 256");

/* All of these functions are in one csect. clang's XCOFF assembler stops
   with an error on a branch to a symbol of another csect (with
   -ffunction-sections each function has its own). */
#define CTX_CSECT __attribute__((section("unix_ctx")))

int             __unix_ctx_save(mcontext_t *m) __attribute__((naked, returns_twice)) CTX_CSECT;
__noreturn void __unix_ctx_load(const mcontext_t *m, int val) __attribute__((naked)) CTX_CSECT;
void            __unix_ctx_start(void) __attribute__((naked)) CTX_CSECT;
int             getcontext(ucontext_t *ucp) __attribute__((naked)) CTX_CSECT;
int swapcontext(ucontext_t *oucp, const ucontext_t *ucp) __attribute__((naked)) CTX_CSECT;

/* Saves the registers in m and returns 0. When __unix_ctx_load loads m,
   the call returns again, with val. */
int
__unix_ctx_save(mcontext_t *m)
{
    __asm__ volatile(SAVE_PPC "li 3, 0\n\t"
                              "blr");
}

/* Loads the registers from m and continues at the saved address, where
   __unix_ctx_save returns val. */
void
__unix_ctx_load(const mcontext_t *m, int val)
{
    __asm__ volatile(LOAD_PPC "mr 3, 4\n\t"
                              "blr");
}

int __unix_getcontext_mask(ucontext_t *ucp);
int __unix_swapcontext_finish(ucontext_t *oucp, const ucontext_t *ucp);

/* The C ends of getcontext and swapcontext. The assembly branches to these
   functions of this file and csect, not to the ones in unix-ucontext.c:
   clang's XCOFF assembler cannot branch to a symbol of another csect. They get
   the caller's return address in lr, so they return to that caller. */
static CTX_CSECT __attribute__((used, noinline)) int
xcoff_getcontext_end(ucontext_t *ucp)
{
    return __unix_getcontext_mask(ucp);
}

static CTX_CSECT __attribute__((used, noinline)) int
xcoff_swapcontext_end(ucontext_t *oucp, const ucontext_t *ucp)
{
    return __unix_swapcontext_finish(oucp, ucp);
}

/* Saves the context in ucp (its mcontext_t is at offset 0), then goes to
   __unix_getcontext_mask(ucp), which saves the signal mask and returns 0
   to the caller. */
int
getcontext(ucontext_t *ucp)
{
    __asm__ volatile(SAVE_PPC "b .xcoff_getcontext_end");
}

/* Saves the context in oucp, then goes to
   __unix_swapcontext_finish(oucp, ucp). */
int
swapcontext(ucontext_t *oucp, const ucontext_t *ucp)
{
    __asm__ volatile(SAVE_PPC "b .xcoff_swapcontext_end");
}

/* The first code of a context from makecontext: calls the function whose
   descriptor is in r30 (__unix_ctx_main) with ucp from r31. */
void
__unix_ctx_start(void)
{
    __asm__ volatile("mr 3, 31\n\t"
                     "lwz 0, 0(30)\n\t"
                     "lwz 2, 4(30)\n\t"
                     "mtctr 0\n\t"
                     "bctrl\n\t"
                     "trap");
}
