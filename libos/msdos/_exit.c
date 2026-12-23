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

#ifdef __MSDOS_KERNEL
/* The state of the process kernel of dos-sdk (kernel.c). It is here, so a
 * program that does not use the kernel does not link kernel.c. */

/* Set in a process of a kernel session: its process ID and that of its
 * parent (0 in the first process, which keeps the PSP as its ID). */
pid_t         __msdos_kpid, __msdos_kppid;

/* Nonzero when this program is in a kernel session. */
unsigned char __msdos_ksession;
#ifdef __DPMI__
/* The end of a process in the kernel of 32-bit DOS: see local-msdos.h. */
void (*__msdos_k32_exit)(int status);
#endif
#endif

void
_exit(int status)
{
    struct __msdos_regs r;
#ifdef __MSDOS_KERNEL
    /* A child of a kernel session ends here (KERNEL_EXIT); the first
     * process ends the session, then exits through DOS. */
#ifdef __DPMI__
    if (__msdos_ksession && __msdos_k32_exit)
        __msdos_k32_exit((status & 0xff) << 8);
#else
    if (__msdos_ksession) {
        uint16_t ax = __MSDOS_KMUX << 8 | __MSDOS_KEXIT;
        __asm__ volatile("int $0x2f"
                         : "+a"(ax)
                         : "b"((uint16_t)((status & 0xff) << 8))
                         : "cx", "dx", "si", "di", "memory", "cc");
    }
#endif
#endif
    for (;;) {
        r = (struct __msdos_regs) { .ax = 0x4c00 | (status & 0xff) };
        __msdos_int21(&r);
    }
}
