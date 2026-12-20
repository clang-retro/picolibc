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

/*
 * getentropy for AmigaOS.
 *
 * AmigaOS has no random source, so this collects timing noise and mixes
 * it into the sponge of entropy-sponge.h: the date and the 50 Hz tick,
 * the task and the stack addresses, exec's dispatch and idle counts, then
 * the number of DateStamp() calls in each of some ticks. On real hardware
 * the interrupts, DMA and the other tasks make these counts jitter. It is
 * not a cryptographic source: a person who knows when the program started
 * and what else ran can guess much of it.
 */

#include "local-amigaos.h"
#include "../fallback/entropy-sponge.h"
#include <errno.h>
#include <unistd.h>

struct datestamp {
    long days, minute, tick;
} __attribute__((__aligned__(4)));

/* Returns the time in 50 Hz ticks since the start of the day. */
static uint32_t
read_ticks(void)
{
    struct datestamp ds;
    __amiga_DateStamp(&ds);
    return (uint32_t)ds.minute * 3000 + (uint32_t)ds.tick;
}

/* Mixes in what changes from one call or one machine to the next. */
static void
collect(void)
{
    struct datestamp ds;
    __amiga_DateStamp(&ds);
    entropy_absorb32((uint32_t)ds.days);
    entropy_absorb32((uint32_t)ds.minute);
    entropy_absorb32((uint32_t)ds.tick);
    entropy_absorb32((uint32_t)(uintptr_t)__amiga_FindTask(NULL));
    entropy_absorb32((uint32_t)(uintptr_t)&ds);
    /* ExecBase IdleCount and DispCount. */
    const volatile uint32_t *exec = SysBase;
    entropy_absorb32(exec[0x118 / 4]);
    entropy_absorb32(exec[0x11c / 4]);
    entropy_jitter(read_ticks, 4);
}

int
getentropy(void *buf, size_t len)
{
    if (len > 256) {
        errno = EIO;
        return -1;
    }
    collect();
    entropy_squeeze(buf, len);
    return 0;
}
