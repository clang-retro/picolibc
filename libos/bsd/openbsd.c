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
 * What only OpenBSD needs: the release check that picks the system call
 * numbers, and the stack protector's guard and handler, which clang
 * calls __guard_local and __stack_smash_handler on OpenBSD.
 */

#include "local-bsd.h"

#ifdef __OpenBSD__

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The newest era until __obsd_init has asked the kernel. */
int __obsd_era = 4;

/* The kernel's kern.osrevision, or a new value until __obsd_init has
 * asked the kernel. */
int __obsd_rev = 299912;

/* Ask the kernel for kern.osrevision and set __obsd_era from it. A kernel
 * that does not answer is taken to be a current one. */
void
__obsd_init(void)
{
    int    mib[2] = { 1, 3 }; /* CTL_KERN, KERN_OSREV */
    int    rev = 0;
    size_t len = sizeof(rev);
    int    e = errno;
    long   r = __bsd_syscall(__OBSD_SYS_sysctl, (long)mib, 2, (long)&rev, (long)&len, 0, 0);
    errno = e;
    if (r < 0)
        return;
    __obsd_rev = rev;
    if (rev < __OBSD_REV_3_6)
        __obsd_era = 0;
    else if (rev < __OBSD_REV_5_5)
        __obsd_era = 1;
    else if (rev < __OBSD_REV_5_9)
        __obsd_era = 2;
    else if (rev < __OBSD_REV_7_1)
        __obsd_era = 3;
    else
        __obsd_era = 4;
}

/* The stack protector's guard value. The kernel fills the
 * .openbsd.randomdata section with random bytes (OpenBSD 5.3 and later);
 * an older kernel leaves it zero, which still finds most overruns. */
long __guard_local __attribute__((section(".openbsd.randomdata"), visibility("hidden"))) = 0;

/* Called by a function whose stack guard was overwritten: say so on
 * standard error and stop the program. */
void __stack_smash_handler(const char func[], int damaged) __attribute__((noreturn));

/* Write a message and stop the program when the stack protector finds damage. */
void
__stack_smash_handler(const char func[], int damaged)
{
    static const char msg[] = "stack overflow in function ";
    (void)damaged;
    write(2, msg, sizeof(msg) - 1);
    write(2, func, strlen(func));
    write(2, "\n", 1);
    abort();
}

#endif /* __OpenBSD__ */
