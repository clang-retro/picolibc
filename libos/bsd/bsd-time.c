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
 * Sleep and interval timers on FreeBSD, NetBSD and OpenBSD.
 */

#include "bsd-unix.h"
#include <sys/time.h>
#include <time.h>

/* The call numbers. NetBSD keeps the calls with a long time_t
 * (COMPAT_50). OpenBSD 5.5 changed time_t to 64 bits and the numbers. */
#if defined(__OpenBSD__)
#define SYS_nanosleep (__obsd_era >= 2 ? 91 : 240)
#define SYS_setitimer (__obsd_era >= 2 ? 69 : 83)
#define SYS_getitimer (__obsd_era >= 2 ? 70 : 86)
#else
#define SYS_nanosleep 240
#define SYS_setitimer 83
#define SYS_getitimer 86
#endif

/* Suspend the process for the time in req. */
int
__unix_nanosleep(const struct timespec *req, struct timespec *rem)
{
    union bsd_time k, kr;
    long           r;
    memset(&kr, 0, sizeof(kr));
    bsd_time_put(&k, req->tv_sec, req->tv_nsec);
    r = bsd_call2(SYS_nanosleep, &k, &kr);
    if (r < 0 && rem) {
        rem->tv_sec = (time_t)bsd_time_sec(&kr);
        rem->tv_nsec = bsd_time_frac(&kr);
    }
    return (int)r;
}

/* The kernel struct itimerval: two timevals, with a 64-bit or a long
 * time_t. */
union bsd_itimer {
    struct bsd_time64 t64[2];
    long              t32[4];
};

/* Put a struct itimerval in the kernel form. */
static void
itimer_to_kernel(union bsd_itimer *k, const struct itimerval *v)
{
    if (BSD_TIME64) {
        k->t64[0].sec = v->it_interval.tv_sec;
        k->t64[0].frac = v->it_interval.tv_usec;
        k->t64[1].sec = v->it_value.tv_sec;
        k->t64[1].frac = v->it_value.tv_usec;
    } else {
        k->t32[0] = (long)v->it_interval.tv_sec;
        k->t32[1] = v->it_interval.tv_usec;
        k->t32[2] = (long)v->it_value.tv_sec;
        k->t32[3] = v->it_value.tv_usec;
    }
}

/* Get a struct itimerval from the kernel form. */
static void
itimer_from_kernel(struct itimerval *v, const union bsd_itimer *k)
{
    if (BSD_TIME64) {
        v->it_interval.tv_sec = (time_t)k->t64[0].sec;
        v->it_interval.tv_usec = k->t64[0].frac;
        v->it_value.tv_sec = (time_t)k->t64[1].sec;
        v->it_value.tv_usec = k->t64[1].frac;
    } else {
        v->it_interval.tv_sec = k->t32[0];
        v->it_interval.tv_usec = k->t32[1];
        v->it_value.tv_sec = k->t32[2];
        v->it_value.tv_usec = k->t32[3];
    }
}

/* Get an interval timer. */
int
getitimer(int which, struct itimerval *v)
{
    union bsd_itimer k;
    memset(&k, 0, sizeof(k));
    if (bsd_call2(SYS_getitimer, which, &k) < 0)
        return -1;
    itimer_from_kernel(v, &k);
    return 0;
}

/* Set an interval timer. */
int
setitimer(int which, const struct itimerval * restrict v, struct itimerval * restrict ov)
{
    union bsd_itimer k, ok;
    memset(&ok, 0, sizeof(ok));
    itimer_to_kernel(&k, v);
    if (bsd_call3(SYS_setitimer, which, &k, ov ? &ok : NULL) < 0)
        return -1;
    if (ov)
        itimer_from_kernel(ov, &ok);
    return 0;
}

/* Send SIGALRM after a number of seconds. Return the seconds that were
 * left of the old alarm. */
unsigned
alarm(unsigned seconds)
{
    struct itimerval v, ov;
    memset(&v, 0, sizeof(v));
    v.it_value.tv_sec = seconds;
    if (setitimer(ITIMER_REAL, &v, &ov) < 0)
        return 0;
    return (unsigned)ov.it_value.tv_sec + (ov.it_value.tv_usec ? 1 : 0);
}
