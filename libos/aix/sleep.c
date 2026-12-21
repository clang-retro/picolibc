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
 * Sleep for the user-level threads of libos/unix. The C library imports
 * no sleep call from /unix (the names of those kernel calls are not
 * known for each AIX release), so the process waits in a loop that reads
 * the clock (gettimer). This uses the processor while it waits.
 */

#define _GNU_SOURCE
#include <errno.h>
#include <time.h>
#include <unistd.h>

int __unix_nanosleep(const struct timespec *req, struct timespec *rem);

/* Waits until the monotonic clock passes the time in req from now. */
int
__unix_nanosleep(const struct timespec *req, struct timespec *rem)
{
    struct timespec now, end;
    if (clock_gettime(CLOCK_MONOTONIC, &end) < 0)
        return -1;
    end.tv_sec += req->tv_sec;
    end.tv_nsec += req->tv_nsec;
    if (end.tv_nsec >= 1000000000L) {
        end.tv_nsec -= 1000000000L;
        end.tv_sec++;
    }
    do {
        if (clock_gettime(CLOCK_MONOTONIC, &now) < 0)
            return -1;
    } while (now.tv_sec < end.tv_sec || (now.tv_sec == end.tv_sec && now.tv_nsec < end.tv_nsec));
    if (rem)
        rem->tv_sec = rem->tv_nsec = 0;
    return 0;
}

/* Waits for a signal. The C library has no signals from the kernel, so
   no signal comes: the process waits until it is stopped. */
int
pause(void)
{
    struct timespec t = { 1, 0 };
    for (;;)
        __unix_nanosleep(&t, NULL);
}
