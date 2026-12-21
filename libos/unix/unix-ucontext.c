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

#include "local-unix.h"
#include "context.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/*
 * The C part of getcontext. context.S saved the registers in ucp and jumps
 * here. Saves the signal mask in ucp and returns 0 to the caller of
 * getcontext.
 */
int __unix_getcontext_mask(ucontext_t *ucp);

/* Save the signal mask in ucp. getcontext calls this after it saves the
 * registers. */
int
__unix_getcontext_mask(ucontext_t *ucp)
{
    sigprocmask(SIG_BLOCK, NULL, &ucp->uc_sigmask);
    return 0;
}

/*
 * Load the context in ucp: set the signal mask, then the registers.
 * Does not return if ucp is good.
 */
int
setcontext(const ucontext_t *ucp)
{
    if (!ucp) {
        errno = EINVAL;
        return -1;
    }
    sigprocmask(SIG_SETMASK, &ucp->uc_sigmask, NULL);
    __unix_ctx_load(&ucp->uc_mcontext, 0);
}

/*
 * The C part of swapcontext. context.S saved the registers in oucp and
 * jumps here. Saves the signal mask in oucp and loads ucp.
 */
int __unix_swapcontext_finish(ucontext_t *oucp, const ucontext_t *ucp);

/* Save the signal mask in oucp and continue with ucp. swapcontext calls
 * this. */
int
__unix_swapcontext_finish(ucontext_t *oucp, const ucontext_t *ucp)
{
    if (!ucp) {
        errno = EINVAL;
        return -1;
    }
    sigprocmask(SIG_SETMASK, &ucp->uc_sigmask, &oucp->uc_sigmask);
    __unix_ctx_load(&ucp->uc_mcontext, 0);
}

#if !defined(__I86__)
/* Write a value of one machine word into a register slot. The n32 ABI
 * of MIPS keeps 64-bit registers, so the slot holds the 64-bit
 * sign-extended value. */
static void
ctx_set(ucontext_t *ucp, int offset, uintptr_t value)
{
    char *slot = (char *)&ucp->uc_mcontext + offset;
#if defined(__mips__) && _MIPS_SIM == _ABIN32
    int64_t v = (int64_t)(intptr_t)value;
    memcpy(slot, &v, sizeof(v));
#else
    memcpy(slot, &value, sizeof(value));
#endif
}
#else
/* Writes the 16-bit word v into the register slot at offset. */
static void
ctx_set16(ucontext_t *ucp, int offset, uint16_t v)
{
    memcpy((char *)&ucp->uc_mcontext + offset, &v, sizeof(v));
}

/* The segment and the offset of a pointer. In the huge model a cast to
 * an integer gives the linear address, so these go through __far. */
#define SEG_OF(p) ((uint16_t)((uint32_t)(void __far *)(p) >> 16))
#define OFF_OF(p) ((uint16_t)(uint32_t)(void __far *)(p))

/*
 * 16-bit DOS: set the registers that start a context from makecontext.
 * SS:SP keeps the segment of ss_sp, so that pointers to the stack and to
 * ss_sp compare as the same object. With far data, if the stack does
 * not fit after the offset of ss_sp, the segment starts at ss_sp. With
 * near data the segment is DGROUP.
 */
static void
i86_start_regs(ucontext_t *ucp)
{
    char    *base = ucp->uc_stack.ss_sp;
    uint16_t seg = SEG_OF(base), off = OFF_OF(base);
    uint32_t top = (uint32_t)off + ucp->uc_stack.ss_size;
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
    if (top > 0xfff0) {
        seg += off >> 4;
        top = (uint32_t)(off & 15) + ucp->uc_stack.ss_size;
    }
#endif
    off = top > 0xfff0 ? 0xfff0 : (uint16_t)top;
#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
    uint32_t pc = (uint32_t)__unix_ctx_start;
#else
    uint16_t pc = (uint16_t)(uintptr_t)__unix_ctx_start;
#endif
    /* No frame pointer (bp). */
    ctx_set16(ucp, CTX_BP, 0);
    ctx_set16(ucp, CTX_SP, off & ~15u);
    ctx_set16(ucp, CTX_SP + 2, seg);
    memcpy((char *)&ucp->uc_mcontext + CTX_PC, &pc, sizeof(pc));
    /* The ucontext_t pointer in si, or with far data in di:si. */
    ctx_set16(ucp, CTX_START, OFF_OF(ucp));
    ctx_set16(ucp, CTX_START + 2, SEG_OF(ucp));
}
#endif

/*
 * Change ucp (from getcontext) so that it calls func with argc int
 * arguments on the stack in ucp->uc_stack. When func returns, the
 * context in ucp->uc_link continues. If uc_link is NULL, the process
 * exits. At most eight arguments are kept.
 */
void
makecontext(ucontext_t *ucp, void (*func)(void), int argc, ...)
{
    va_list   ap;
    int       i;
    uintptr_t sp;

    if (argc < 0)
        argc = 0;
    if (argc > 8)
        argc = 8;
    va_start(ap, argc);
    for (i = 0; i < argc; i++)
        ucp->uc_mcontext.__mc_argv[i] = va_arg(ap, int);
    va_end(ap);
    ucp->uc_mcontext.__mc_func = func;
    ucp->uc_mcontext.__mc_argc = argc;

    /* Take the registers that stay the same (gp on MIPS, the floating
     * point control registers) from this function. */
    if (__unix_ctx_save(&ucp->uc_mcontext) != 0)
        return;

#if defined(__I86__)
    (void)sp;
    i86_start_regs(ucp);
#else
    sp = (uintptr_t)((char *)ucp->uc_stack.ss_sp + ucp->uc_stack.ss_size);
    sp &= ~(uintptr_t)15;
#if defined(__sparc__)
    /* A register save area (64 bytes), the hidden argument and six
     * argument words, for the function that __unix_ctx_start calls. */
    sp -= 96;
    memset((void *)sp, 0, 96);
    ctx_set(ucp, CTX_FPTR, 0);
    ctx_set(ucp, CTX_RET, 0);
#elif defined(__powerpc__)
    /* A frame with a null back chain and a word for the link register. */
    sp -= 16;
    memset((void *)sp, 0, 16);
#elif defined(__mips__)
    /* The argument save area of the o32 ABI, and some more. */
    sp -= 32;
#elif defined(__x86_64__)
    /* No frame pointer (rbp). __unix_ctx_start keeps the stack aligned
     * to 16 bytes at its call. */
    ctx_set(ucp, 8, 0);
#elif defined(__i386__)
    /* No frame pointer (ebp). */
    ctx_set(ucp, 24, 0);
#elif defined(__ia64__)
    {
        /* A function pointer is the address of a descriptor: the entry
         * address, then gp. The register stack grows up from the bottom
         * of the stack area. The new context starts with an empty frame,
         * and with no NaT bits in r4-r7. */
        const uintptr_t *desc = (const uintptr_t *)(void *)__unix_ctx_start;
        uint64_t         pfs;

        sp -= 16; /* the scratch area of the callee */
        memcpy(&pfs, (char *)&ucp->uc_mcontext + CTX_PFS, sizeof(pfs));
        pfs &= ~(((uint64_t)1 << 38) - 1);
        ctx_set(ucp, CTX_PFS, pfs);
        ctx_set(ucp, CTX_BSP, ((uintptr_t)ucp->uc_stack.ss_sp + 7) & ~(uintptr_t)7);
        ctx_set(ucp, CTX_RNAT, 0);
        ctx_set(ucp, CTX_NATS, 0);
        ctx_set(ucp, CTX_GP, desc[1]);
        ctx_set(ucp, CTX_SP, sp);
        ctx_set(ucp, CTX_PC, desc[0]);
        ctx_set(ucp, CTX_START, (uintptr_t)ucp);
        return;
    }
#endif
    ctx_set(ucp, CTX_SP, sp);
#if defined(__sparc__)
    /* __unix_ctx_load returns with retl, to the saved %o7 plus 8. */
    ctx_set(ucp, CTX_PC, (uintptr_t)__unix_ctx_start - 8);
#elif defined(_AIX) && defined(__powerpc__)
    /* XCOFF: a function pointer is the address of its descriptor, whose
     * first word is the code address. __unix_ctx_start calls the
     * descriptor in r30 (unix-context-xcoff.c). */
    ctx_set(ucp, CTX_PC, *(const uintptr_t *)(const void *)__unix_ctx_start);
    ctx_set(ucp, 168, (uintptr_t)__unix_ctx_main);
#else
    ctx_set(ucp, CTX_PC, (uintptr_t)__unix_ctx_start);
#endif
    ctx_set(ucp, CTX_START, (uintptr_t)ucp);
#endif
}

/* The type of a function with n int arguments. */
typedef void (*fn0)(void);
typedef void (*fn1)(int);
typedef void (*fn2)(int, int);
typedef void (*fn3)(int, int, int);
typedef void (*fn4)(int, int, int, int);
typedef void (*fn5)(int, int, int, int, int);
typedef void (*fn6)(int, int, int, int, int, int);
typedef void (*fn7)(int, int, int, int, int, int, int);
typedef void (*fn8)(int, int, int, int, int, int, int, int);

/*
 * The first C code of a context from makecontext. Calls the function
 * with its arguments, then continues with uc_link, or exits.
 */
void
__unix_ctx_main(ucontext_t *ucp)
{
    mcontext_t *m = &ucp->uc_mcontext;
    int        *a = m->__mc_argv;

    switch (m->__mc_argc) {
    case 0:
        ((fn0)m->__mc_func)();
        break;
    case 1:
        ((fn1)(void *)m->__mc_func)(a[0]);
        break;
    case 2:
        ((fn2)(void *)m->__mc_func)(a[0], a[1]);
        break;
    case 3:
        ((fn3)(void *)m->__mc_func)(a[0], a[1], a[2]);
        break;
    case 4:
        ((fn4)(void *)m->__mc_func)(a[0], a[1], a[2], a[3]);
        break;
    case 5:
        ((fn5)(void *)m->__mc_func)(a[0], a[1], a[2], a[3], a[4]);
        break;
    case 6:
        ((fn6)(void *)m->__mc_func)(a[0], a[1], a[2], a[3], a[4], a[5]);
        break;
    case 7:
        ((fn7)(void *)m->__mc_func)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
        break;
    default:
        ((fn8)(void *)m->__mc_func)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
        break;
    }
    if (ucp->uc_link)
        setcontext(ucp->uc_link);
    exit(0);
}
