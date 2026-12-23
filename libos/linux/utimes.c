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

#include "local-linux.h"
#include <stddef.h>
#include <sys/time.h>

/* Set the access and modification times of path. NULL times sets both to
 * the current time. The kernel takes pairs of longs. */
int
utimes(const char *path, const struct timeval times[2])
{
    struct {
        long sec, frac;
    } k[2], *kp = NULL;
    int i;

    if (times) {
        for (i = 0; i < 2; i++) {
            if ((time_t)(long)times[i].tv_sec != times[i].tv_sec) {
                errno = EOVERFLOW;
                return -1;
            }
            k[i].sec = (long)times[i].tv_sec;
            k[i].frac = (long)times[i].tv_usec;
#ifndef LINUX_SYS_utimes
            k[i].frac *= 1000;
#endif
        }
        kp = k;
    }
#ifdef LINUX_SYS_utimes
    return _syscall(LINUX_SYS_utimes, path, kp);
#else
    return _syscall(LINUX_SYS_utimensat, LINUX_AT_FDCWD, path, kp, 0);
#endif
}
