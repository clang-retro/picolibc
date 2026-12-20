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

#include "local-unix.h"
#include <signal.h>
#include <string.h>
#include <sys/time.h>
#include <sys/timeb.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>

/*
 * Clocks, sleeps and timers for all UNIX layers. They use gettimeofday,
 * times, setitimer and __unix_nanosleep from the OS layer.
 */

/* Return the CPU time of the process in seconds and nanoseconds. */
static int
cpu_time(struct timespec *ts)
{
    struct tms t;
    long       hz = sysconf(_SC_CLK_TCK);
    uint64_t   ticks;
    if (times(&t) == (clock_t)-1)
        return -1;
    ticks = (uint64_t)(t.tms_utime + t.tms_stime);
    ts->tv_sec = (time_t)(ticks / (uint64_t)hz);
    ts->tv_nsec = (long)((ticks % (uint64_t)hz) * (1000000000UL / (uint64_t)hz));
    return 0;
}

/* Get the time of a clock. */
int
clock_gettime(clockid_t id, struct timespec *ts)
{
    struct timeval tv;
    switch (id) {
    case CLOCK_REALTIME:
    case CLOCK_REALTIME_COARSE:
    case CLOCK_MONOTONIC:
    case CLOCK_MONOTONIC_RAW:
    case CLOCK_MONOTONIC_COARSE:
    case CLOCK_BOOTTIME:
        /* The monotonic clock is the time of day: the systems do not
         * give a clock that does not change when the date is set. */
        if (gettimeofday(&tv, NULL) < 0)
            return -1;
        ts->tv_sec = tv.tv_sec;
        ts->tv_nsec = (long)tv.tv_usec * 1000;
        return 0;
    case CLOCK_PROCESS_CPUTIME_ID:
    case CLOCK_THREAD_CPUTIME_ID:
        return cpu_time(ts);
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Get the resolution of a clock. */
int
clock_getres(clockid_t id, struct timespec *res)
{
    struct timespec ts;
    if (clock_gettime(id, &ts) < 0)
        return -1;
    if (res) {
        res->tv_sec = 0;
        if (id == CLOCK_PROCESS_CPUTIME_ID || id == CLOCK_THREAD_CPUTIME_ID)
            res->tv_nsec = 1000000000L / sysconf(_SC_CLK_TCK);
        else
            res->tv_nsec = 1000;
    }
    return 0;
}

/* Set the time of a clock. This is not supported. */
int
clock_settime(clockid_t id, const struct timespec *ts)
{
    (void)ts;
    /* Setting the date needs a privileged call that this library does
     * not use. */
    errno = id == CLOCK_REALTIME ? EPERM : EINVAL;
    return -1;
}

/* Sleep. With threads, let the other threads run. */
int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L || req->tv_sec < 0) {
        errno = EINVAL;
        return -1;
    }
    if (__pt_active) {
        /* Let the other threads run while this thread sleeps. */
        struct timespec abs;
        __unix_deadline(&abs, req);
        __pt_sleep_until(&abs);
        if (rem)
            rem->tv_sec = rem->tv_nsec = 0;
        return 0;
    }
    return __unix_nanosleep(req, rem);
}

/* Sleep for microseconds. */
int
usleep(useconds_t us)
{
    struct timespec ts;
    ts.tv_sec = us / 1000000;
    ts.tv_nsec = (long)(us % 1000000) * 1000;
    return nanosleep(&ts, NULL);
}

/* Get the time in seconds and milliseconds. */
int
ftime(struct timeb *tb)
{
    struct timeval tv;
    if (gettimeofday(&tv, NULL) < 0)
        return -1;
    tb->time = tv.tv_sec;
    tb->millitm = (unsigned short)(tv.tv_usec / 1000);
    tb->timezone = 0;
    tb->dstflag = 0;
    return 0;
}
