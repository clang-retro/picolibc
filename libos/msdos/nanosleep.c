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

#include "local-msdos.h"
#include <time.h>
#include <unistd.h>

/* The thread switch of thread.c, which pthread_create sets. */
void (*__msdos_yield_hook)(void);

/* Give the time to the other threads, or (with no threads) the rest of the
 * time slice to Windows, OS/2 or DOSBox (INT 2Fh function 1680h). */
static void
sleep_idle(void)
{
    if (__msdos_yield_hook)
        __msdos_yield_hook();
    else {
#ifdef __MSDOS_KERNEL
        /* The other processes of a process kernel session first. */
        __msdos_kernel_yield();
#endif
        __asm__ volatile("int $0x2f" : : "a"(0x1680) : "memory", "cc");
    }
}

/* DOS has no sleep call; wait on the clock, while the other threads run.
 * A signal handler ends the wait with EINTR, and *rem is the time that
 * was left. */
int
nanosleep(const struct timespec *req, struct timespec *rem)
{
    if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L || req->tv_sec < 0) {
        errno = EINVAL;
        return -1;
    }
    int64_t  s;
    uint16_t c;
    __msdos_time(&s, &c);
    int64_t  end = s * 100 + c + req->tv_sec * 100 + (req->tv_nsec + 9999999L) / 10000000L;
    int64_t  now;
    unsigned sigs = __msdos_sig_count;
    do {
        __msdos_time(&s, &c);
        now = s * 100 + c;
        if (sigs != __msdos_sig_count && now < end) {
            if (rem) {
                rem->tv_sec = (time_t)((end - now) / 100);
                rem->tv_nsec = (long)((end - now) % 100) * 10000000L;
            }
            errno = EINTR;
            return -1;
        }
        if (now < end)
            sleep_idle();
    } while (now < end);
    if (rem) {
        rem->tv_sec = 0;
        rem->tv_nsec = 0;
    }
    return 0;
}

/* Wait for usec microseconds. */
int
usleep(useconds_t usec)
{
    struct timespec t = { (time_t)(usec / 1000000UL), (long)(usec % 1000000UL) * 1000L };
    return nanosleep(&t, NULL);
}
