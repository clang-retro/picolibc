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
#include <signal.h>
#include <unistd.h>

/*
 * The calls to the process kernel of clang-retro/dos-sdk (KERNEL.COM,
 * docs/dos/kernel.md there): INT 2Fh with AH = CBh. The kernel gives
 * 16-bit DOS programs fork, waitpid and the other process calls; without
 * it they fail as before.
 */

#ifdef __MSDOS_KERNEL

/* Set in a process of a kernel session: its process ID and that of its
 * parent (0 in the first process, which keeps the PSP as its ID). */
pid_t              __msdos_kpid, __msdos_kppid;

/* Nonzero when this program started a kernel session (it called fork). */
unsigned char      __msdos_ksession;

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
    uint16_t ax = __MSDOS_KMUX << 8 | fn, cf;
    __asm__ volatile("int $0x2f\n\t"
                     "sbbw %%si, %%si"
                     : "+a"(ax), "+b"(*bx), "+c"(*cx), "+d"(*dx), "=S"(cf)
                     :
                     : "di", "memory", "cc");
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

/* The pending signal table of sigcore.c, which the kernel sets. */
extern volatile unsigned char __msdos_sig_async[_NSIG];

/*
 * Returns the segment of the data at P: DS for a near pointer.
 */
static uint16_t
data_seg(const volatile void *p)
{
    uint16_t seg = __MSDOS_SEG(p);
    if (!seg)
        __asm__("movw %%ds, %0" : "=r"(seg));
    return seg;
}

/*
 * Starts a kernel session for this program, if none runs: gives the
 * kernel the pending signal table (KERNEL_SIGINIT), which also starts the
 * session. Then signals from other processes come through the table.
 *
 * Returns 1 in a session, or 0 when no kernel is resident.
 */
int
__msdos_kernel_session(void)
{
    if (__msdos_ksession)
        return 1;
    if (!__msdos_kernel())
        return 0;
    uint16_t ax = __MSDOS_KMUX << 8 | __MSDOS_KSIGINIT;
    uint16_t bx = __MSDOS_OFF(__msdos_sig_async), cx = data_seg(&__msdos_sig_check);
    uint16_t dx = __MSDOS_OFF(&__msdos_sig_check), es = data_seg(__msdos_sig_async);
    __asm__ volatile("pushw %%es\n\t"
                     "movw %[es], %%es\n\t"
                     "int $0x2f\n\t"
                     "popw %%es"
                     : "+a"(ax), "+b"(bx), "+c"(cx), "+d"(dx)
                     : [es] "rm"(es)
                     : "si", "di", "memory", "cc");
    __msdos_sig_init();
    __msdos_ksession = 1;
    return 1;
}

/*
 * Ends this process because of signal SIG: in a session, the wait status
 * of its parent tells the signal. Without a session, or in the first
 * process, the program exits with the code 128 + SIG, as a shell reports
 * a signal.
 */
void
__msdos_kernel_die(int sig)
{
    if (__msdos_ksession) {
        uint16_t bx = (uint16_t)(sig & 0x7f), cx = 0, dx = 0;
        __msdos_kernel_call(__MSDOS_KEXIT, &bx, &cx, &dx);
        __msdos_ksession = 0;
    }
    _exit(128 + sig);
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
