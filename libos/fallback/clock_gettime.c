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
 * clock_gettime and clock_getres for systems that have gettimeofday only
 * (SCO, AIX and AIX PS/2). CLOCK_REALTIME is the time of day.
 * CLOCK_MONOTONIC is the time of day too, but it never goes back: if the
 * date is set back, it stays at the last time it gave until the time of
 * day passes that time. The program has one thread, so no lock is needed.
 */

#define _GNU_SOURCE
#include <errno.h>
#include <sys/time.h>
#include <time.h>

/* The time of day as a timespec in *ts. Returns 0, or -1 with errno. */
static int
time_of_day(struct timespec *ts)
{
    struct timeval tv;
    if (gettimeofday(&tv, NULL) < 0)
        return -1;
    ts->tv_sec = tv.tv_sec;
    ts->tv_nsec = (long)tv.tv_usec * 1000;
    return 0;
}

/* Gets the time of clock id in *ts. Returns 0, or -1 with errno (EINVAL
   for a clock that the system does not have). */
int
clock_gettime(clockid_t id, struct timespec *ts)
{
    static struct timespec last;
    switch (id) {
    case CLOCK_REALTIME:
        return time_of_day(ts);
    case CLOCK_MONOTONIC:
        if (time_of_day(ts) < 0)
            return -1;
        if (ts->tv_sec < last.tv_sec ||
            (ts->tv_sec == last.tv_sec && ts->tv_nsec < last.tv_nsec))
            *ts = last;
        else
            last = *ts;
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Gets the resolution of clock id in *res: one microsecond, that of
   gettimeofday. Returns 0, or -1 with EINVAL for a clock that the system
   does not have. */
int
clock_getres(clockid_t id, struct timespec *res)
{
    if (id != CLOCK_REALTIME && id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    if (res) {
        res->tv_sec = 0;
        res->tv_nsec = 1000;
    }
    return 0;
}
