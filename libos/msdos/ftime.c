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

/* ftime of <sys/timeb.h> and stime of <time.h>, on the DOS clock. As
 * time() does, these take the DOS clock as UTC. */

#include "local-msdos.h"
#include <sys/timeb.h>
#include <time.h>

/* Put the time of the DOS clock in *TP: seconds since 1970 and
 * milliseconds. The time zone fields come from tzset (TZ). */
int
ftime(struct timeb *tp)
{
    int64_t  sec;
    uint16_t centi;
    __msdos_time(&sec, &centi);
    tzset();
    tp->time = (time_t)sec;
    tp->millitm = (unsigned short)(centi * 10);
    tp->timezone = (short)(timezone / 60);
    tp->dstflag = (short)daylight;
    return 0;
}

/* Set the DOS clock to *TP, seconds since 1970. Return 0, or -1 and set
 * errno. */
int
stime(const time_t *tp)
{
    struct tm tm;
    if (!gmtime_r(tp, &tm) || tm.tm_year < 80 || tm.tm_year > 207) {
        errno = EINVAL;
        return -1;
    }
    struct __msdos_regs r = { .ax = 0x2b00,
                              .cx = (uint16_t)(tm.tm_year + 1900),
                              .dx = (uint16_t)((tm.tm_mon + 1) << 8 | tm.tm_mday) };
    __msdos_int21(&r);
    if (r.ax & 0xff) {
        errno = EINVAL;
        return -1;
    }
    r = (struct __msdos_regs) { .ax = 0x2d00,
                                .cx = (uint16_t)(tm.tm_hour << 8 | tm.tm_min),
                                .dx = (uint16_t)(tm.tm_sec << 8) };
    __msdos_int21(&r);
    if (r.ax & 0xff) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}
