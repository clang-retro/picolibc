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
 * The layout of mcontext_t for each CPU. context.S and ucontext.c use
 * these byte offsets. mcontext_t is at offset 0 of ucontext_t.
 *
 * Each register has a slot of 8 bytes. On a 32-bit CPU the register
 * goes in the first 4 bytes of its slot. The floating-point registers
 * start at byte CTX_FP.
 *
 *   CTX_SP     the stack pointer of the caller
 *   CTX_PC     the address that the context continues at
 *   CTX_START  a callee-saved register; makecontext puts the
 *              ucontext_t pointer in it for __unix_ctx_start
 */

#ifndef _UNIX_CONTEXT_H_
#define _UNIX_CONTEXT_H_

#define CTX_FP 256

#if defined(__x86_64__)
/* rbx, rbp, r12-r15, rsp, rip, mxcsr and the x87 control word */
#define CTX_START 0
#define CTX_SP    48
#define CTX_PC    56
#elif defined(__i386__)
/* ebx, esi, edi, ebp, esp, eip and the x87 control word */
#define CTX_START 0
#define CTX_SP    32
#define CTX_PC    40
#elif defined(__mips__)
/* s0-s7, s8, gp, sp, ra and the FCSR; f20-f31 or f24-f31 */
#define CTX_START 0
#define CTX_SP    80
#define CTX_PC    88
#elif defined(__sparc__)
/* l0-l7, i0-i7, sp (o6) and the return address (o7) */
#define CTX_START 0
#define CTX_FPTR  112
#define CTX_RET   120
#define CTX_SP    128
#define CTX_PC    136
#elif defined(__powerpc__)
/* r1, lr, cr, r2, r13-r31; f14-f31 and the FPSCR */
#define CTX_SP    0
#define CTX_PC    8
#define CTX_START 176
#elif defined(__m68k__)
/* d2-d7 and a2-a6 (movem order), sp, pc */
#define CTX_START 24
#define CTX_SP    48
#define CTX_PC    56
#elif defined(__ia64__)
/*
 * r4-r7 (st8.spill), sp (r12), tp (r13), gp (r1), b0-b5, ar.pfs, ar.bsp
 * (after flushrs), ar.rnat, ar.unat of the caller, ar.lc, pr, ar.fpsr and
 * the ar.unat with the NaT bits of r4-r7. f2-f5 and f16-f31 (16 bytes
 * each) start at CTX_FP. A new context has its register stack (ar.bsp)
 * at the bottom of its stack area and its memory stack at the top.
 */
#define CTX_START 0
#define CTX_SP    32
#define CTX_TP    40
#define CTX_GP    48
#define CTX_PC    56
#define CTX_PFS   104
#define CTX_BSP   112
#define CTX_RNAT  120
#define CTX_UNAT  128
#define CTX_LC    136
#define CTX_PR    144
#define CTX_FPSR  152
#define CTX_NATS  160
#elif defined(__I86__)
/* 16-bit DOS, two bytes for each register: si, di, bp, ds, sp, ss, ip,
   cs. With far data, CTX_START holds a far pointer in si (offset) and di
   (segment). */
#define CTX_START 0
#define CTX_BP    4
#define CTX_SP    8
#define CTX_PC    12
#else
#error "libos/unix: no context switch for this CPU"
#endif

#endif /* _UNIX_CONTEXT_H_ */
