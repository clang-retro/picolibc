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

#include "local-solaris.h"

#ifdef __sparc__
long
__solaris_syscall(long n, long a, long b, long c, long d)
{
    register long g1 __asm__("g1") = n;
    register long o0 __asm__("o0") = a;
    register long o1 __asm__("o1") = b;
    register long o2 __asm__("o2") = c;
    register long o3 __asm__("o3") = d;
    long          err;
    /* The carry flag says whether the call failed. */
    __asm__ volatile("ta 8\n\t"
                     "addx %%g0, 0, %5"
                     : "+r"(g1), "+r"(o0), "+r"(o1), "+r"(o2), "+r"(o3), "=r"(err)
                     :
                     : "o4", "o5", "cc", "memory");
    if (err)
        return __solaris_error(o0);
    return o0;
}
#endif /* __sparc__; the x86 __solaris_syscall is in syscall-i386.S */

/* Solaris uses the SVR4 numbers. The first 34 are the same as picolibc's. */
long
__solaris_error(long e)
{
    int r;
    switch (e) {
    case 35:
        r = ENOMSG;
        break;
    case 36:
        r = EIDRM;
        break;
    case 45:
        r = EDEADLK;
        break;
    case 46:
        r = ENOLCK;
        break;
    case 78:
        r = ENAMETOOLONG;
        break;
    case 79:
        r = EOVERFLOW;
        break;
    case 89:
        r = ENOSYS;
        break;
    case 90:
        r = ELOOP;
        break;
    case 93:
        r = ENOTEMPTY;
        break;
    case 95:
        r = ENOTSOCK;
        break;
    case 122:
        r = EOPNOTSUPP;
        break;
    case 145:
        r = ETIMEDOUT;
        break;
    case 151:
        r = ESTALE;
        break;
    default:
        r = e <= 34 ? (int)e : EINVAL;
        break;
    }
    errno = r;
    return -1;
}

/*
 * Solaris 11 has the *at calls in place of open, stat and the others.
 * sysinfo(SI_RELEASE) gives "5.N", which every Solaris 2.x has.
 */
int
__solaris_use_at(void)
{
    static int at = -1;
    if (at < 0) {
        char rel[32] = { 0 };
        at = 0;
        if (__solaris_call(__SOLARIS_SYS_systeminfo, 3, rel, sizeof(rel) - 1) >= 0 && rel[0] == '5'
            && rel[1] == '.') {
            int minor = 0;
            for (char *p = rel + 2; *p >= '0' && *p <= '9'; p++)
                minor = minor * 10 + (*p - '0');
            at = minor >= 11;
        }
    }
    return at;
}
