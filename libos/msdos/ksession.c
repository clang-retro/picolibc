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

/* The start of a session of the process kernel of dos-sdk, and the end of
 * a process by a signal. These are apart from kernel.c, which _exit
 * links into each program, because they link the signal code. */

#ifdef __MSDOS_KERNEL

/* The pending signal table of sigcore.c, which the kernel sets. */
extern volatile unsigned char __msdos_sig_async[_NSIG];

#ifndef __DPMI__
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
#endif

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
#ifdef __DPMI__
    /* The kernel of 32-bit DOS knows the signal table (dpmi/kernel32.c). */
    if (__msdos_k32_start())
        return 0;
#else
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
    /* AX is 0, or an error (the carry flag is set). A program that a
     * process of a session started cannot start its own session: it runs
     * as a plain DOS program. */
    if (ax)
        return 0;
#endif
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

#endif
