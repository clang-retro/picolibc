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
 * getentropy for Atari TOS.
 *
 * TOS has no random source, so this collects timing noise and mixes it
 * into the sponge of entropy-sponge.h: the date and time, the 200 Hz
 * timer, the XBIOS Random() number, the basepage and the stack addresses,
 * then the number of timer readings in each of some 200 Hz ticks. On real
 * hardware the interrupts and DMA make these counts jitter. It is not a
 * cryptographic source: a person who knows when the program started can
 * guess much of it.
 */

#include "local-tos.h"
#include "../fallback/entropy-sponge.h"
#include <errno.h>
#include <unistd.h>

/* Returns the 200 Hz timer. */
static uint32_t
read_hz200(void)
{
    return (uint32_t)__tos_hz200();
}

/* Mixes in what changes from one call or one machine to the next. */
static void
collect(void)
{
    entropy_absorb((uint16_t)__tos_Tgetdate());
    entropy_absorb((uint16_t)__tos_Tgettime());
    entropy_absorb32((uint32_t)__TOS_V(14, 0x11)); /* Random() */
    entropy_absorb32((uint32_t)(uintptr_t)_base);
    uint32_t local;
    entropy_absorb32((uint32_t)(uintptr_t)&local);
    entropy_jitter(read_hz200, 16);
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
