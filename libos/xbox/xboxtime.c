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

#include "local-xbox.h"
#include <sys/time.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>

/* 100 ns units from 1601-01-01 (NT time) to 1970-01-01. */
#define NT_TO_UNIX 116444736000000000LL

/* Return the seconds since 1970 of the NT time NT_TIME, and its
 * nanoseconds in *NSEC when NSEC is not NULL. */
int64_t
__xbox_unix_seconds(int64_t nt_time, long *nsec)
{
    int64_t t = nt_time - NT_TO_UNIX;
    int64_t s = t / 10000000LL;
    int64_t r = t % 10000000LL;
    if (r < 0) {
        r += 10000000LL;
        s--;
    }
    if (nsec)
        *nsec = (long)r * 100L;
    return s;
}

/* The performance counter in nanoseconds. */
static void
monotonic(struct timespec *tp)
{
    static uint64_t freq;
    if (!freq)
        freq = KeQueryPerformanceFrequency();
    uint64_t c = KeQueryPerformanceCounter();
    tp->tv_sec = (time_t)(c / freq);
    tp->tv_nsec = (long)((c % freq) * 1000000000ULL / freq);
}

int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    int64_t t;
    long    ns;
    KeQuerySystemTime(&t);
    tv->tv_sec = __xbox_unix_seconds(t, &ns);
    tv->tv_usec = ns / 1000;
    return 0;
}

int
clock_gettime(clockid_t clock_id, struct timespec *tp)
{
    if (clock_id == CLOCK_MONOTONIC) {
        monotonic(tp);
        return 0;
    }
    if (clock_id != CLOCK_REALTIME) {
        errno = EINVAL;
        return -1;
    }
    int64_t t;
    long    ns;
    KeQuerySystemTime(&t);
    tp->tv_sec = __xbox_unix_seconds(t, &ns);
    tp->tv_nsec = ns;
    return 0;
}

int
clock_getres(clockid_t clock_id, struct timespec *res)
{
    if (clock_id != CLOCK_REALTIME && clock_id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    if (res) {
        res->tv_sec = 0;
        res->tv_nsec = 100;
    }
    return 0;
}

int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L || req->tv_sec < 0) {
        errno = EINVAL;
        return -1;
    }
    /* A negative interval is relative, in 100 ns units. */
    int64_t interval = -((int64_t)req->tv_sec * 10000000LL + (req->tv_nsec + 99) / 100);
    KeDelayExecutionThread(0, 0, &interval);
    if (rem)
        rem->tv_sec = rem->tv_nsec = 0;
    return 0;
}

/* The time since the program started, as its process time. */
clock_t
times(struct tms *buf)
{
    static struct timespec start;
    struct timespec        now;
    if (!start.tv_sec && !start.tv_nsec)
        monotonic(&start);
    monotonic(&now);
    clock_t t = (clock_t)((now.tv_sec - start.tv_sec) * CLOCKS_PER_SEC
                          + (now.tv_nsec - start.tv_nsec) / (1000000000L / CLOCKS_PER_SEC));
    if (buf) {
        buf->tms_utime = t;
        buf->tms_stime = 0;
        buf->tms_cutime = 0;
        buf->tms_cstime = 0;
    }
    return t;
}

pid_t
getpid(void)
{
    return 1;
}
