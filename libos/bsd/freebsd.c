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
 * What only FreeBSD needs: the release check. FreeBSD/powerpc changed
 * time_t from 32 to 64 bits in FreeBSD 12, and the structures that the
 * kernel gives (stat, gettimeofday) changed with it.
 */

#include "local-bsd.h"

#ifdef __FreeBSD__

/* The kernel's release, kern.osreldate (for example 1203000 for 12.3). */
int __fbsd_rel;

/* Ask the kernel for kern.osreldate and set __fbsd_rel from it. If the
 * kernel does not answer, __fbsd_rel stays 0, which is an old release. */
void
__fbsd_init(void)
{
    int    mib[2] = { 1, 24 }; /* CTL_KERN, KERN_OSRELDATE */
    int    rel = 0;
    size_t len = sizeof(rel);
    int    e = errno;
    if (__bsd_syscall(__FBSD_SYS_sysctl, (long)mib, 2, (long)&rel, (long)&len, 0, 0) == 0)
        __fbsd_rel = rel;
    errno = e;
}

#endif /* __FreeBSD__ */
