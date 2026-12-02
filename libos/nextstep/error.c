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

#include "local-nextstep.h"

/*
 * NeXTSTEP error numbers 35 and up (from NEXTSTEP 3.3's <sys/errno.h>)
 * and the picolibc error numbers for them. Numbers 72 to 77 are not used.
 * The NeXT-only errors 80 to 86 (power off, device error, executable
 * format errors) get the nearest picolibc error.
 */
static const unsigned char nx_errors[] = {
    [35 - 35] = EAGAIN,          /* EWOULDBLOCK */
    [36 - 35] = EINPROGRESS,     /* EINPROGRESS */
    [37 - 35] = EALREADY,        /* EALREADY */
    [38 - 35] = ENOTSOCK,        /* ENOTSOCK */
    [39 - 35] = EDESTADDRREQ,    /* EDESTADDRREQ */
    [40 - 35] = EMSGSIZE,        /* EMSGSIZE */
    [41 - 35] = EPROTOTYPE,      /* EPROTOTYPE */
    [42 - 35] = ENOPROTOOPT,     /* ENOPROTOOPT */
    [43 - 35] = EPROTONOSUPPORT, /* EPROTONOSUPPORT */
    [44 - 35] = ESOCKTNOSUPPORT, /* ESOCKTNOSUPPORT */
    [45 - 35] = EOPNOTSUPP,      /* EOPNOTSUPP */
    [46 - 35] = EPFNOSUPPORT,    /* EPFNOSUPPORT */
    [47 - 35] = EAFNOSUPPORT,    /* EAFNOSUPPORT */
    [48 - 35] = EADDRINUSE,      /* EADDRINUSE */
    [49 - 35] = EADDRNOTAVAIL,   /* EADDRNOTAVAIL */
    [50 - 35] = ENETDOWN,        /* ENETDOWN */
    [51 - 35] = ENETUNREACH,     /* ENETUNREACH */
    [52 - 35] = ENETRESET,       /* ENETRESET */
    [53 - 35] = ECONNABORTED,    /* ECONNABORTED */
    [54 - 35] = ECONNRESET,      /* ECONNRESET */
    [55 - 35] = ENOBUFS,         /* ENOBUFS */
    [56 - 35] = EISCONN,         /* EISCONN */
    [57 - 35] = ENOTCONN,        /* ENOTCONN */
    [58 - 35] = ESHUTDOWN,       /* ESHUTDOWN */
    [59 - 35] = ETOOMANYREFS,    /* ETOOMANYREFS */
    [60 - 35] = ETIMEDOUT,       /* ETIMEDOUT */
    [61 - 35] = ECONNREFUSED,    /* ECONNREFUSED */
    [62 - 35] = ELOOP,           /* ELOOP */
    [63 - 35] = ENAMETOOLONG,    /* ENAMETOOLONG */
    [64 - 35] = EHOSTDOWN,       /* EHOSTDOWN */
    [65 - 35] = EHOSTUNREACH,    /* EHOSTUNREACH */
    [66 - 35] = ENOTEMPTY,       /* ENOTEMPTY */
    [67 - 35] = EPROCLIM,        /* EPROCLIM */
    [68 - 35] = EUSERS,          /* EUSERS */
    [69 - 35] = EDQUOT,          /* EDQUOT */
    [70 - 35] = ESTALE,          /* ESTALE */
    [71 - 35] = EREMOTE,         /* EREMOTE */
    [78 - 35] = EDEADLK,         /* EDEADLK */
    [79 - 35] = ENOLCK,          /* ENOLCK */
    [80 - 35] = EIO,             /* EPWROFF */
    [81 - 35] = EIO,             /* EDEVERR */
    [82 - 35] = EINVAL,          /* ENOINIT */
    [83 - 35] = ENOEXEC,         /* EBADEXEC */
    [84 - 35] = ENOEXEC,         /* EBADARCH */
    [85 - 35] = ENOEXEC,         /* ESHLIBVERS */
    [86 - 35] = ENOEXEC,         /* EBADMACHO */
    [87 - 35] = ENOSYS,          /* ENOSYS */
};

/*
 * Set errno for a NeXTSTEP error number. The first 34 are the same as
 * picolibc's, except 11, which is EAGAIN.
 */
long
__nextstep_error(long e)
{
    int r = EINVAL;
    if (e == 11)
        r = EAGAIN;
    else if (e > 0 && e <= 34)
        r = (int)e;
    else if (e >= 35 && e < 35 + (long)sizeof(nx_errors) && nx_errors[e - 35])
        r = nx_errors[e - 35];
    errno = r;
    return -1;
}
