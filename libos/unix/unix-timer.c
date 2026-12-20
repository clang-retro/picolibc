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
#include <time.h>
#include <unistd.h>

/*
 * ualarm and the POSIX timers, for all UNIX layers and DOS. They use
 * setitimer and getitimer of the OS layer.
 */

/* Send SIGALRM after microseconds, and then at intervals. */
useconds_t
ualarm(useconds_t value, useconds_t interval)
{
    struct itimerval it, old;
    it.it_value.tv_sec = value / 1000000;
    it.it_value.tv_usec = value % 1000000;
    it.it_interval.tv_sec = interval / 1000000;
    it.it_interval.tv_usec = interval % 1000000;
    if (setitimer(ITIMER_REAL, &it, &old) < 0)
        return (useconds_t)-1;
    return (useconds_t)(old.it_value.tv_sec * 1000000 + old.it_value.tv_usec);
}

/*
 * POSIX timers. The process has one timer: the ITIMER_REAL interval
 * timer, which sends SIGALRM.
 */

static int timer_used;

/* Make the timer of the process. */
int
timer_create(clockid_t id, struct sigevent * restrict ev, timer_t * restrict t)
{
    if (id != CLOCK_REALTIME && id != CLOCK_MONOTONIC) {
        errno = EINVAL;
        return -1;
    }
    if (ev && (ev->sigev_notify != SIGEV_SIGNAL || ev->sigev_signo != SIGALRM)) {
        errno = ENOTSUP;
        return -1;
    }
    if (timer_used) {
        errno = EAGAIN;
        return -1;
    }
    timer_used = 1;
    *t = 1;
    return 0;
}

/* Remove the timer. */
int
timer_delete(timer_t t)
{
    struct itimerval it;
    if (t != 1 || !timer_used) {
        errno = EINVAL;
        return -1;
    }
    memset(&it, 0, sizeof(it));
    setitimer(ITIMER_REAL, &it, NULL);
    timer_used = 0;
    return 0;
}

/* Copy a timespec to a timeval, rounding up to whole microseconds. */
static void
ts_to_tv(struct timeval *tv, const struct timespec *ts)
{
    tv->tv_sec = ts->tv_sec;
    tv->tv_usec = (suseconds_t)((ts->tv_nsec + 999) / 1000);
    if (tv->tv_usec >= 1000000) {
        tv->tv_sec++;
        tv->tv_usec -= 1000000;
    }
}

/* Copy an itimerval to an itimerspec. */
static void
it_to_its(struct itimerspec *its, const struct itimerval *it)
{
    its->it_interval.tv_sec = it->it_interval.tv_sec;
    its->it_interval.tv_nsec = (long)it->it_interval.tv_usec * 1000;
    its->it_value.tv_sec = it->it_value.tv_sec;
    its->it_value.tv_nsec = (long)it->it_value.tv_usec * 1000;
}

/* Get the time that is left on the timer. */
int
timer_gettime(timer_t t, struct itimerspec *v)
{
    struct itimerval it;
    if (t != 1 || !timer_used) {
        errno = EINVAL;
        return -1;
    }
    if (getitimer(ITIMER_REAL, &it) < 0)
        return -1;
    it_to_its(v, &it);
    return 0;
}

/* Start or stop the timer. */
int
timer_settime(timer_t t, int flags, const struct itimerspec * restrict v,
              struct itimerspec * restrict ov)
{
    struct itimerval it, old;
    struct timespec  value = v->it_value;
    if (t != 1 || !timer_used) {
        errno = EINVAL;
        return -1;
    }
    if ((flags & TIMER_ABSTIME) && (value.tv_sec || value.tv_nsec)) {
        struct timespec now;
        clock_gettime(CLOCK_REALTIME, &now);
        if (value.tv_sec < now.tv_sec
            || (value.tv_sec == now.tv_sec && value.tv_nsec <= now.tv_nsec)) {
            value.tv_sec = 0;
            value.tv_nsec = 1;
        } else {
            value.tv_sec -= now.tv_sec;
            value.tv_nsec -= now.tv_nsec;
            if (value.tv_nsec < 0) {
                value.tv_nsec += 1000000000L;
                value.tv_sec--;
            }
        }
    }
    ts_to_tv(&it.it_value, &value);
    ts_to_tv(&it.it_interval, &v->it_interval);
    if (setitimer(ITIMER_REAL, &it, &old) < 0)
        return -1;
    if (ov)
        it_to_its(ov, &old);
    return 0;
}

/* Return the overrun count of the timer: always 0. */
int
timer_getoverrun(timer_t t)
{
    if (t != 1 || !timer_used) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}
