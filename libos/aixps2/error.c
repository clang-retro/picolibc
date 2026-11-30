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

#include "local-aixps2.h"

/*
 * AIX PS/2's error numbers (<sys/errno.h>): the first 34 are the same as
 * picolibc's, the rest mostly System V's, with the BSD network ones from
 * 54 and its own for ELOOP, ENAMETOOLONG, ENOTEMPTY and ENOSYS.
 */
long
__aixps2_error(long e)
{
    static const unsigned char net[] = {
        /* 54 to 81 */
        EWOULDBLOCK,  EINPROGRESS,  EALREADY,        ENOTSOCK,        EDESTADDRREQ, EMSGSIZE,
        EPROTOTYPE,   ENOPROTOOPT,  EPROTONOSUPPORT, ESOCKTNOSUPPORT, EOPNOTSUPP,   EPFNOSUPPORT,
        EAFNOSUPPORT, EADDRINUSE,   EADDRNOTAVAIL,   ENETDOWN,        ENETUNREACH,  ENETRESET,
        ECONNABORTED, ECONNRESET,   ENOBUFS,         EISCONN,         ENOTCONN,     ESHUTDOWN,
        ETIMEDOUT,    ECONNREFUSED, EHOSTDOWN,       EHOSTUNREACH,
    };
    int r;
    if (e >= 1 && e <= 34)
        r = (int)e;
    else if (e >= 54 && e <= 81)
        r = net[e - 54];
    else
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
        case 49:
            r = ENOLCK;
            break;
        case 52:
            r = ESTALE;
            break;
        case 85:
            r = ELOOP;
            break;
        case 86:
            r = ENAMETOOLONG;
            break;
        case 87:
            r = ENOTEMPTY;
            break;
        case 88:
            r = EDQUOT;
            break;
        case 109:
            r = ENOSYS;
            break;
        default:
            r = EINVAL;
            break;
        }
    errno = r;
    return -1;
}
