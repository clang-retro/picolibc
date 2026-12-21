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

#include "local-os2.h"
#include <errno.h>
#include <sys/time.h>
#include <time.h>

/* The clock is local time; the time zone, when OS/2 2.x knows it, gives
 * UTC. */
int
gettimeofday(struct timeval * restrict tv, void * restrict tz)
{
    (void)tz;
    struct __os2_datetime dt;
    if (DosGetDateTime(&dt))
        return -1;
    unsigned short date = (unsigned short)(((dt.year - 1980) << 9) | (dt.month << 5) | dt.day);
    unsigned short time = (unsigned short)((dt.hours << 11) | (dt.minutes << 5));
    long           t = __os2_unix_time(date, time) + dt.seconds;
    if (dt.timezone != -1)
        t += (long)dt.timezone * 60;
    if (tv) {
        tv->tv_sec = t;
        tv->tv_usec = (long)dt.hundredths * 10000;
    }
    return 0;
}

#ifndef __i386__
/* The thread switch of the cooperative threads (libos/msdos/thread.c),
 * which pthread_create sets on 16-bit OS/2. */
void       (*__msdos_yield_hook)(void);
static int ms_count(unsigned long *ms);
#endif

/* Waits for the time req. On 16-bit OS/2 with threads, the other threads
 * run while this thread waits. */
int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L || req->tv_sec < 0) {
        errno = EINVAL;
        return -1;
    }
    unsigned long ms = (unsigned long)req->tv_sec * 1000 + (req->tv_nsec + 999999) / 1000000;
#ifndef __i386__
    unsigned long start, now;
    if (__msdos_yield_hook && !ms_count(&start)) {
        /* The other threads run in the hook. DosSleep(0) gives the rest of
         * the time slice to the other programs. The difference of two
         * counts is correct when the count wraps. */
        do {
            __msdos_yield_hook();
            __os2_sleep(0);
        } while (!ms_count(&now) && now - start < ms);
        ms = 0;
    }
#endif
    if (ms)
        __os2_sleep(ms);
    if (rem)
        rem->tv_sec = rem->tv_nsec = 0;
    return 0;
}

/* CLOCK_MONOTONIC counts the milliseconds since the system started, which
 * wrap after 49 days: QSV_MS_COUNT on 32-bit OS/2, and the msecs field of
 * the global information segment (DosGetInfoSeg) on 16-bit OS/2. */
static int
ms_count(unsigned long *ms)
{
#ifdef __i386__
    return DosQuerySysInfo(__OS2_QSV_MS_COUNT, __OS2_QSV_MS_COUNT, ms, sizeof(*ms));
#else
    __os2_word global, local;
    if (DosGetInfoSeg(&global, &local))
        return -1;
    /* GINFOSEG: the time in seconds, then the milliseconds. */
    *ms = *(volatile unsigned long __far *)(((unsigned long)global << 16) | 4);
    return 0;
#endif
}

int
clock_gettime(clockid_t clock_id, struct timespec *tp)
{
    switch (clock_id) {
    case CLOCK_REALTIME: {
        struct timeval tv;
        if (gettimeofday(&tv, NULL) < 0) {
            errno = EINVAL;
            return -1;
        }
        tp->tv_sec = tv.tv_sec;
        tp->tv_nsec = tv.tv_usec * 1000;
        return 0;
    }
    case CLOCK_MONOTONIC: {
        unsigned long ms;
        if (ms_count(&ms)) {
            errno = EINVAL;
            return -1;
        }
        tp->tv_sec = ms / 1000;
        tp->tv_nsec = (long)(ms % 1000) * 1000000;
        return 0;
    }
    default:
        errno = EINVAL;
        return -1;
    }
}

int
clock_getres(clockid_t clock_id, struct timespec *res)
{
    if (clock_id != CLOCK_REALTIME && clock_id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    if (res) {
        /* The clock ticks every 31 or 32 ms. */
        res->tv_sec = 0;
        res->tv_nsec = 32000000;
    }
    return 0;
}
