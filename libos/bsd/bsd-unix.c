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
 * Helpers of the BSD UNIX calls (bsd-*.c): calls with two results, the
 * release of NetBSD, sysctl, and the signal sets and open flags of the
 * kernel.
 */

#include "bsd-unix.h"
#include <fcntl.h>

#ifdef __x86_64__
/* The second result of the last call (rdx). syscall-x86_64.S sets it. */
long __bsd_rv1 __attribute__((visibility("hidden")));
#endif

/* Make call n with one argument. The kernel gives two results: return
 * the first, and put the second in *r1. On a 32-bit CPU, the two results
 * come back as the two halves of a long long, in the order of the
 * registers: the first result is the high half on a big-endian CPU. */
long
__bsd_call2(long n, long a, long *r1)
{
#ifdef __x86_64__
    long r = __bsd_syscall(n, a, 0, 0, 0, 0, 0);
    if (r == -1)
        return -1;
    *r1 = __bsd_rv1;
    return r;
#else
    long long v = __bsd_syscall64(n, a, 0, 0, 0, 0, 0);
    long      hi = (long)(v >> 32), lo = (long)(unsigned long)v;
    if (v == -1LL)
        return -1;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    *r1 = lo;
    return hi;
#else
    *r1 = hi;
    return lo;
#endif
#endif
}

/* Get or set a kernel value by its name (a list of n numbers). */
int
__bsd_sysctl(const int *name, unsigned n, void *old, size_t *oldlen, const void *new, size_t newlen)
{
    return (int)bsd_call6(202, name, n, old, oldlen, new, newlen);
}

#ifdef __NetBSD__
/* The kernel's kern.osrevision. */
int __nbsd_rev;

/* Ask the kernel for kern.osrevision and set __nbsd_rev from it. If the
 * kernel does not answer, __nbsd_rev stays 0, which is an old release. */
void
__nbsd_init(void)
{
    int    mib[2] = { BSD_CTL_KERN, BSD_KERN_OSREV };
    int    rev = 0;
    size_t len = sizeof(rev);
    int    e = errno;
    if (__bsd_sysctl(mib, 2, &rev, &len, NULL, 0) == 0)
        __nbsd_rev = rev;
    errno = e;
}
#endif

/* Change a picolibc signal set to the kernel set. The signal numbers are
 * the same: signal n is bit n - 1 of the kernel set. */
void
__bsd_set_to_kernel(bsd_sigset_t *k, const sigset_t *s)
{
    int sig;
    memset(k, 0, sizeof(*k));
    for (sig = 1; sig < _NSIG; sig++)
        if (sigismember(s, sig))
            k->bits[(sig - 1) / 32] |= (uint32_t)1 << ((sig - 1) % 32);
}

/* Change a kernel signal set to the picolibc set. */
void
__bsd_set_from_kernel(sigset_t *s, const bsd_sigset_t *k)
{
    int sig;
    sigemptyset(s);
    for (sig = 1; sig < _NSIG; sig++)
        if (k->bits[(sig - 1) / 32] & ((uint32_t)1 << ((sig - 1) % 32)))
            sigaddset(s, sig);
}

/* The BSD open flags, the same on the three BSDs. */
#define K_O_NONBLOCK 0x0004
#define K_O_APPEND   0x0008
#define K_O_SYNC     0x0080
#define K_O_CREAT    0x0200
#define K_O_TRUNC    0x0400
#define K_O_EXCL     0x0800
#define K_O_NOCTTY   0x8000

/* Change picolibc open flags to BSD open flags. */
long
__bsd_oflags_to_kernel(int flags)
{
    long k = flags & O_ACCMODE;
    if (flags & O_APPEND)
        k |= K_O_APPEND;
    if (flags & O_SYNC)
        k |= K_O_SYNC;
    if (flags & O_NONBLOCK)
        k |= K_O_NONBLOCK;
    if (flags & O_CREAT)
        k |= K_O_CREAT;
    if (flags & O_TRUNC)
        k |= K_O_TRUNC;
    if (flags & O_EXCL)
        k |= K_O_EXCL;
    if (flags & O_NOCTTY)
        k |= K_O_NOCTTY;
    return k;
}

/* Change BSD open flags to picolibc open flags. */
int
__bsd_oflags_from_kernel(long k)
{
    int flags = (int)(k & O_ACCMODE);
    if (k & K_O_APPEND)
        flags |= O_APPEND;
    if (k & K_O_SYNC)
        flags |= O_SYNC;
    if (k & K_O_NONBLOCK)
        flags |= O_NONBLOCK;
    return flags;
}
