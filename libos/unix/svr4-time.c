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

#include "svr4.h"
#include <poll.h>
#include <sys/time.h>
#include <unistd.h>

/*
 * Timers and sleeps on IRIX and Solaris.
 */

/* The kernel timespec and itimerval use longs. */
struct svr4_timespec {
    long sec, nsec;
};

struct svr4_itimerval {
    long int_sec, int_usec;
    long val_sec, val_usec;
};

/* Sleep with the kernel call. Old kernels sleep with poll. */
int
__unix_nanosleep(const struct timespec *req, struct timespec *rem)
{
    struct svr4_timespec k = { (long)req->tv_sec, req->tv_nsec };
    struct svr4_timespec kr = { 0, 0 };
    long                 r = svr4_call2(SYS_nanosleep, &k, &kr);

    if (r < 0 && errno == ENOSYS) {
        /* Old kernels: sleep with poll, in milliseconds. */
        long long ms = (long long)req->tv_sec * 1000 + (req->tv_nsec + 999999) / 1000000;
        if (ms > 0x7fffffff)
            ms = 0x7fffffff;
        r = svr4_call3(SYS_poll, 0, 0, (long)ms);
        if (r >= 0) {
            if (rem)
                rem->tv_sec = rem->tv_nsec = 0;
            return 0;
        }
    }
    if (r < 0 && rem) {
        rem->tv_sec = kr.sec;
        rem->tv_nsec = kr.nsec;
    }
    return r < 0 ? -1 : 0;
}

/* Send SIGALRM after seconds. Return the seconds that were left. */
unsigned
alarm(unsigned seconds)
{
    return (unsigned)svr4_call1(SYS_alarm, seconds);
}

/* Get an interval timer. */
int
getitimer(int which, struct itimerval *v)
{
    struct svr4_itimerval k;
    if (svr4_call2(SYS_getitimer, which, &k) < 0)
        return -1;
    v->it_interval.tv_sec = k.int_sec;
    v->it_interval.tv_usec = k.int_usec;
    v->it_value.tv_sec = k.val_sec;
    v->it_value.tv_usec = k.val_usec;
    return 0;
}

/* Set an interval timer. */
int
setitimer(int which, const struct itimerval * restrict v, struct itimerval * restrict ov)
{
    struct svr4_itimerval k, ko;
    k.int_sec = (long)v->it_interval.tv_sec;
    k.int_usec = (long)v->it_interval.tv_usec;
    k.val_sec = (long)v->it_value.tv_sec;
    k.val_usec = (long)v->it_value.tv_usec;
    if (svr4_call3(SYS_setitimer, which, &k, &ko) < 0)
        return -1;
    if (ov) {
        ov->it_interval.tv_sec = ko.int_sec;
        ov->it_interval.tv_usec = ko.int_usec;
        ov->it_value.tv_sec = ko.val_sec;
        ov->it_value.tv_usec = ko.val_usec;
    }
    return 0;
}
