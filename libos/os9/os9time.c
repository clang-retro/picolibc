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

#include "local-os9.h"
#include <sys/time.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>

/*
 * Returns the days from 1970-01-01 to the given Gregorian date.
 */
static long
days_from_civil(int y, unsigned m, unsigned d)
{
    y -= m <= 2;
    long     era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

/*
 * Reads the clock with F$Time in Gregorian format with ticks: the seconds
 * since 1970 (local time taken as UTC) and the nanoseconds from the tick
 * count. Returns 0, or -1 with errno set.
 */
static int
now(int64_t *sec, long *nsec)
{
    struct __os9_regs r = { .d0 = 2 };
    int               err = __OS9_CALL(F_Time, r);
    if (err)
        return __os9_error(err);
    unsigned long t = r.d0, d = r.d1;
    unsigned      rate = r.d3 >> 16, tick = r.d3 & 0xFFFF;
    *sec = (int64_t)days_from_civil(d >> 16, (d >> 8) & 0xFF, d & 0xFF) * 86400
        + ((t >> 16) & 0xFF) * 3600 + ((t >> 8) & 0xFF) * 60 + (t & 0xFF);
    *nsec = (rate && tick < rate) ? (long)((uint64_t)tick * 1000000000 / rate) : 0;
    return 0;
}

/*
 * Returns the time of day.
 */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    int64_t sec;
    long    nsec;
    if (now(&sec, &nsec) < 0)
        return -1;
    if (tv) {
        tv->tv_sec = sec;
        tv->tv_usec = nsec / 1000;
    }
    return 0;
}

/*
 * CLOCK_REALTIME and CLOCK_MONOTONIC both read the system clock.
 */
int
clock_gettime(clockid_t clock_id, struct timespec *tp)
{
    if (clock_id != CLOCK_REALTIME && clock_id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    int64_t sec;
    long    nsec;
    if (now(&sec, &nsec) < 0)
        return -1;
    tp->tv_sec = sec;
    tp->tv_nsec = nsec;
    return 0;
}

/*
 * The resolution is one clock tick, taken as 1/100 second when F$Time
 * gives no tick rate.
 */
int
clock_getres(clockid_t clock_id, struct timespec *res)
{
    if (clock_id != CLOCK_REALTIME && clock_id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    struct __os9_regs r = { .d0 = 2 };
    unsigned          rate = 100;
    if (!__OS9_CALL(F_Time, r) && (r.d3 >> 16))
        rate = r.d3 >> 16;
    if (res) {
        res->tv_sec = 0;
        res->tv_nsec = 1000000000L / rate;
    }
    return 0;
}

/*
 * Sleeps with F$Sleep, in 256ths of a second. A signal ends the sleep
 * early.
 */
int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L || req->tv_sec < 0) {
        errno = EINVAL;
        return -1;
    }
    uint64_t units
        = (uint64_t)req->tv_sec * 256 + ((uint64_t)req->tv_nsec * 256 + 999999999) / 1000000000;
    if (units == 0)
        return 0;
    if (units > 0x7fffffff)
        units = 0x7fffffff;
    struct __os9_regs r = { .d0 = 0x80000000UL | (unsigned long)units };
    int               err = __OS9_CALL(F_Sleep, r);
    if (err)
        return __os9_error(err);
    if (r.d0) {
        /* Woken early: d0 is the number of ticks left. */
        if (rem) {
            rem->tv_sec = r.d0 / 100;
            rem->tv_nsec = (r.d0 % 100) * 10000000L;
        }
        errno = EINTR;
        return -1;
    }
    return 0;
}

/*
 * Returns the process ID.
 */
pid_t
getpid(void)
{
    struct __os9_regs r = { 0 };
    __OS9_CALL(F_ID, r);
    return (unsigned short)r.d0;
}
