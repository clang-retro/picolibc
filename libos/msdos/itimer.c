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
 * The interval timers of DOS: setitimer, getitimer and alarm. The timers
 * count the ticks of the BIOS clock (0040:006Ch), about 18.2 each second.
 * DOS runs one process, so the three timers (ITIMER_REAL, ITIMER_VIRTUAL
 * and ITIMER_PROF) all count the real time. The signal check of each DOS
 * call (sigcore.c) reads the clock and marks SIGALRM, SIGVTALRM or
 * SIGPROF when a timer ends.
 */

#include "local-msdos.h"
#include <signal.h>
#include <sys/time.h>
#include <unistd.h>

extern void                   (*__msdos_sig_timer)(void);
extern volatile unsigned char __msdos_sig_async[_NSIG];

/* The BIOS clock goes back to 0 at midnight, after this many ticks. */
#define TICKS_PER_DAY 0x1800B0UL

/* A tick is 65536 periods of the 1193182 Hz timer. */
#define TIMER_HZ 1193182ULL

struct timer {
    uint32_t end;      /* the tick at which the timer ends; 0: off */
    uint32_t interval; /* ticks to start again; 0: once */
};

static struct timer        timers[3];
static uint32_t            last_raw, day_base;

/* The signal of each timer. */
static const unsigned char timer_sig[3] = { SIGALRM, SIGVTALRM, SIGPROF };

/* The tick count since the first call: the BIOS count, with a day added
 * each time it goes back to 0. */
static uint32_t
now_ticks(void)
{
    uint32_t raw;
    __msdos_fromfar(&raw, 0x40, 0x6c, sizeof(raw));
    if (raw < last_raw)
        day_base += TICKS_PER_DAY;
    last_raw = raw;
    return day_base + raw;
}

/* Microseconds to ticks, rounded up; a time that is not 0 is one tick at
 * least. */
static uint32_t
to_ticks(const struct timeval *tv)
{
    uint64_t us = (uint64_t)tv->tv_sec * 1000000UL + (uint64_t)tv->tv_usec;
    if (us == 0)
        return 0;
    return (uint32_t)((us * TIMER_HZ + 65536ULL * 1000000ULL - 1) / (65536ULL * 1000000ULL));
}

/* Ticks to a time. */
static void
from_ticks(struct timeval *tv, uint32_t ticks)
{
    uint64_t us = (uint64_t)ticks * 65536ULL * 1000000ULL / TIMER_HZ;
    tv->tv_sec = (time_t)(us / 1000000UL);
    tv->tv_usec = (suseconds_t)(us % 1000000UL);
}

/* The timer check of the signal code: mark the signal of each timer that
 * ended, and start it again if it has an interval. */
static void
check_timers(void)
{
    uint32_t now = now_ticks();
    int      i, running = 0;
    for (i = 0; i < 3; i++) {
        struct timer *t = &timers[i];
        if (!t->end)
            continue;
        if ((int32_t)(now - t->end) >= 0) {
            __msdos_sig_async[timer_sig[i]] = 1;
            if (t->interval) {
                t->end += t->interval;
                /* Skip the periods that were lost. */
                if ((int32_t)(now - t->end) >= 0)
                    t->end = now + t->interval;
            } else {
                t->end = 0;
            }
        }
        if (t->end)
            running = 1;
    }
    if (!running)
        __msdos_sig_timer = NULL;
}

/* Get the time to the end of timer which, and its interval. */
int
getitimer(int which, struct itimerval *v)
{
    struct timer *t;
    uint32_t      now;
    if (which < ITIMER_REAL || which > ITIMER_PROF) {
        errno = EINVAL;
        return -1;
    }
    t = &timers[which - ITIMER_REAL];
    now = now_ticks();
    from_ticks(&v->it_interval, t->interval);
    from_ticks(&v->it_value, t->end && (int32_t)(t->end - now) > 0 ? t->end - now : 0);
    if (t->end && !v->it_value.tv_sec && !v->it_value.tv_usec)
        v->it_value.tv_usec = 1;
    return 0;
}

/* Start or stop timer which. */
int
setitimer(int which, const struct itimerval * restrict v, struct itimerval * restrict old)
{
    struct timer *t;
    uint32_t      ticks;
    if (which < ITIMER_REAL || which > ITIMER_PROF || !v || v->it_value.tv_usec < 0
        || v->it_value.tv_usec >= 1000000 || v->it_interval.tv_usec < 0
        || v->it_interval.tv_usec >= 1000000) {
        errno = EINVAL;
        return -1;
    }
    if (old)
        getitimer(which, old);
    t = &timers[which - ITIMER_REAL];
    ticks = to_ticks(&v->it_value);
    t->interval = to_ticks(&v->it_interval);
    t->end = ticks ? now_ticks() + ticks : 0;
    if (t->end == 0 && ticks)
        t->end = 1;
    if (ticks) {
        __msdos_sig_init();
        __msdos_sig_timer = check_timers;
        __msdos_sig_check = 1;
    }
    return 0;
}

/* Send SIGALRM after seconds. Returns the seconds that were left of the
 * last alarm. */
unsigned
alarm(unsigned seconds)
{
    struct itimerval v = { { 0, 0 }, { (time_t)seconds, 0 } }, old;
    setitimer(ITIMER_REAL, &v, &old);
    return (unsigned)old.it_value.tv_sec
        + (old.it_value.tv_usec >= 500000 || (old.it_value.tv_sec == 0 && old.it_value.tv_usec));
}
