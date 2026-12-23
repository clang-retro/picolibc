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

#include "local-msdos.h"
#include <unistd.h>

/*
 * The calls to the process kernel of clang-retro/dos-sdk (KERNEL.COM,
 * docs/dos/kernel.md there): INT 2Fh with AH = CBh. The kernel gives
 * 16-bit DOS programs fork, waitpid and the other process calls; without
 * it they fail as before.
 */

#ifdef __MSDOS_KERNEL

/* -1 before the first check, then 1 when a kernel of interface version 2
 * or later is resident, else 0. */
static signed char present = -1;

/*
 * Calls function FN of the kernel.
 *
 *   bx, cx, dx  the registers for the call; on return, those of the
 *               kernel (DX also on an error)
 *
 * Returns AX of the kernel, or -1 with errno set when the kernel sets the
 * carry flag.
 */
int
__msdos_kernel_call(unsigned fn, uint16_t *bx, uint16_t *cx, uint16_t *dx)
{
#ifdef __DPMI__
    /* The kernel is a part of the library (dpmi/kernel32.c). */
    int      k = __msdos_k32_call ? __msdos_k32_call(fn, bx, cx, dx) : -0x100;
    uint16_t cf = k < 0, ax = (uint16_t)(k < 0 ? -k : k);
#else
    uint16_t ax = __MSDOS_KMUX << 8 | fn, cf;
    __asm__ volatile("int $0x2f\n\t"
                     "sbbw %%si, %%si"
                     : "+a"(ax), "+b"(*bx), "+c"(*cx), "+d"(*dx), "=S"(cf)
                     :
                     : "di", "memory", "cc");
#endif
    /* A signal from another process can wait now (KERNEL_SIGINIT). */
    if (__msdos_sig_check && __msdos_sig_poller)
        __msdos_sig_poller();
    if (!cf)
        return ax;
    switch (ax) {
    case __MSDOS_KENOXMS:
    case __MSDOS_KENOMEM:
        errno = ENOMEM;
        break;
    case __MSDOS_KEAGAIN:
        errno = EAGAIN;
        break;
    case __MSDOS_KECHILD:
        errno = ECHILD;
        break;
    case __MSDOS_KEBUSY:
        errno = EBUSY;
        break;
    case __MSDOS_KEINVAL:
        errno = EINVAL;
        break;
    case __MSDOS_KESRCH:
        errno = ESRCH;
        break;
    case __MSDOS_KEMFILE:
        errno = EMFILE;
        break;
    case __MSDOS_KEINTR:
        errno = EINTR;
        break;
    case __MSDOS_KEPERM:
        errno = EPERM;
        break;
    default:
        errno = ENOSYS;
        break;
    }
    return -1;
}

/*
 * Tells whether the kernel is resident (interface version 2 or later).
 * The answer is kept after the first call.
 */
int
__msdos_kernel(void)
{
#ifdef __DPMI__
    /* The kernel of 32-bit DOS is linked when a session can start. */
    present = __msdos_k32_call != 0;
#endif
    if (present < 0) {
        uint16_t bx = 0, cx = 0, dx = 0;
        uint16_t ax = __MSDOS_KMUX << 8;
        __asm__ volatile("int $0x2f"
                         : "+a"(ax), "+b"(bx), "+c"(cx), "+d"(dx)
                         :
                         : "si", "di", "memory", "cc");
        present = (ax & 0xff) == 0xff && bx == 0x4352 && dx >= 0x0002;
    }
    return present;
}

/*
 * Gives the processor to another process of the session, if one can run.
 * Does nothing outside a session.
 */
void
__msdos_kernel_yield(void)
{
    if (__msdos_ksession) {
        uint16_t bx = 0, cx = 0, dx = 0;
        __msdos_kernel_call(__MSDOS_KYIELD, &bx, &cx, &dx);
    }
}

#endif
