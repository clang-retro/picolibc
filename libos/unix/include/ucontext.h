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

#ifndef _UCONTEXT_H_
#define _UCONTEXT_H_

#include <sys/cdefs.h>
#include <signal.h>

_BEGIN_STD_C

/*
 * The registers of a user context. The layout is private to the C
 * library (libos/unix/context.h). It is not the layout of the kernel.
 */
typedef struct {
    unsigned long long __mc_regs[32];
#if defined(__ia64__)
    /* f2-f5 and f16-f31, 16 bytes each (stf.spill). */
    long double __mc_fpregs[20];
#else
    unsigned long long __mc_fpregs[20];
#endif
    void               (*__mc_func)(void);
    int                __mc_argc;
    int                __mc_argv[8];
} mcontext_t;

/*
 * A user context. uc_mcontext must stay the first member: the assembly
 * code in libos/unix/context.S finds it at offset 0.
 */
typedef struct ucontext {
    mcontext_t       uc_mcontext;
    struct ucontext *uc_link;
    sigset_t         uc_sigmask;
    stack_t          uc_stack;
} ucontext_t;

int  getcontext(ucontext_t *__ucp) __returns_twice;
int  setcontext(const ucontext_t *__ucp);
void makecontext(ucontext_t *__ucp, void (*__func)(void), int __argc, ...);
int  swapcontext(ucontext_t  *__restrict __oucp, const ucontext_t  *__restrict __ucp)
    __returns_twice;

_END_STD_C

#endif /* _UCONTEXT_H_ */
