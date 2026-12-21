/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 Keith Packard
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

#include "local-linux.h"
#include "local-time.h"

/* The user-mode threads (libos/unix), when the library has them. */
extern int __pt_active __weak;
int        __pt_sleep_until(const struct timespec *abstime) __weak;
void       __unix_deadline(struct timespec *abs, const struct timespec *rel) __weak;

int        __linux_nanosleep(const struct timespec *request, struct timespec *remain);

/* Sleep. With threads, let the other threads run while this thread
 * sleeps. */
int
nanosleep(const struct timespec *request, struct timespec *remain)
{
    if (&__pt_active && __pt_active && request->tv_nsec >= 0 && request->tv_nsec < 1000000000L
        && request->tv_sec >= 0) {
        struct timespec abs;
        __unix_deadline(&abs, request);
        __pt_sleep_until(&abs);
        if (remain)
            remain->tv_sec = remain->tv_nsec = 0;
        return 0;
    }
    return __linux_nanosleep(request, remain);
}

/* Sleep the whole process with the nanosleep system call. */
int
__linux_nanosleep(const struct timespec *request, struct timespec *remain)
{
    struct __kernel_timespec k_request, k_remain, *k_remainp;
    int                      ret;

    k_request.tv_sec = request->tv_sec;
    k_request.tv_nsec = request->tv_nsec;
    if (remain)
        k_remainp = &k_remain;
    else
        k_remainp = NULL;
    ret = syscall(LINUX_SYS_nanosleep, &k_request, k_remainp);
    if (ret < 0) {
        if (remain && errno != EINVAL) {
            remain->tv_sec = k_remain.tv_sec;
            remain->tv_nsec = k_remain.tv_nsec;
        }
    }
    return ret;
}
