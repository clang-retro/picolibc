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
 * A 512-bit sponge on the ChaCha8 permutation, for the getentropy of the
 * systems that have no random source of their own (AmigaOS and Atari TOS).
 * The system file collects timing noise with entropy_absorb() and
 * entropy_absorb32(), and entropy_squeeze() writes the output. The state
 * is kept between calls, so each call also gets what the earlier calls
 * collected.
 */

#ifndef _ENTROPY_SPONGE_H_
#define _ENTROPY_SPONGE_H_

#include <stddef.h>
#include <stdint.h>

#define ENTROPY_RATE 8 /* 32-bit words absorbed and squeezed per permutation */

static uint32_t entropy_state[16] = {
    /* "expand 32-byte k", so that the state is never all zero. */
    0x61707865,
    0x3320646e,
    0x79622d32,
    0x6b206574,
};
static uint8_t entropy_absorbed; /* 16-bit halves absorbed since the permutation */

/* Rotates X left by N bits. */
static uint32_t
entropy_rotl(uint32_t x, int n)
{
    return (x << n) | (x >> (32 - n));
}

#define ENTROPY_QR(a, b, c, d)                                                       \
    (s[a] += s[b], s[d] = entropy_rotl(s[d] ^ s[a], 16), s[c] += s[d],               \
     s[b] = entropy_rotl(s[b] ^ s[c], 12), s[a] += s[b],                             \
     s[d] = entropy_rotl(s[d] ^ s[a], 8), s[c] += s[d], s[b] = entropy_rotl(s[b] ^ s[c], 7))

/* Applies the ChaCha8 permutation to the state. */
static void
entropy_permute(void)
{
    uint32_t *s = entropy_state;
    for (int i = 0; i < 4; i++) {
        ENTROPY_QR(0, 4, 8, 12);
        ENTROPY_QR(1, 5, 9, 13);
        ENTROPY_QR(2, 6, 10, 14);
        ENTROPY_QR(3, 7, 11, 15);
        ENTROPY_QR(0, 5, 10, 15);
        ENTROPY_QR(1, 6, 11, 12);
        ENTROPY_QR(2, 7, 8, 13);
        ENTROPY_QR(3, 4, 9, 14);
    }
    entropy_absorbed = 0;
}

/* Mixes the 16-bit value V into the state. */
static void
entropy_absorb(uint16_t v)
{
    entropy_state[entropy_absorbed >> 1] ^= (uint32_t)v << ((entropy_absorbed & 1) * 16);
    if (++entropy_absorbed == ENTROPY_RATE * 2)
        entropy_permute();
}

/* Mixes the 32-bit value V into the state. */
static void
entropy_absorb32(uint32_t v)
{
    entropy_absorb((uint16_t)v);
    entropy_absorb((uint16_t)(v >> 16));
}

/*
 * Mixes in ROUNDS readings of the free-running counter READ: each reading
 * comes after a delay loop whose length depends on the previous reading,
 * and with it goes the number of loops until the counter changed. The
 * interrupts, DMA and the different clocks of the CPU and the counter make
 * the readings jitter.
 */
static void
entropy_jitter(uint32_t (*read)(void), int rounds)
{
    uint32_t last = read();
    for (int i = 0; i < rounds; i++) {
        volatile uint32_t spin = (last & 31) + 8;
        while (spin)
            spin--;
        uint32_t now, loops = 0;
        do {
            now = read();
        } while (now == last && ++loops < 4096);
        entropy_absorb32(now);
        entropy_absorb((uint16_t)loops);
        last = now;
    }
}

/* Writes LEN bytes of output to BUF, permuting the state before each block. */
static void
entropy_squeeze(void *buf, size_t len)
{
    uint8_t *out = buf;
    while (len) {
        entropy_permute();
        size_t n = len < ENTROPY_RATE * 4 ? len : ENTROPY_RATE * 4;
        for (size_t i = 0; i < n; i++)
            out[i] = (uint8_t)(entropy_state[i >> 2] >> ((i & 3) * 8));
        out += n;
        len -= n;
    }
    /* Forget the output: the next call can not find it from the state. */
    for (int i = 0; i < ENTROPY_RATE; i++)
        entropy_state[i] = 0;
    entropy_permute();
}

#endif /* _ENTROPY_SPONGE_H_ */
