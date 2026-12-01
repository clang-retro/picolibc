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
 * A simple heap in one segment, for the far heap of the near data models
 * and the near heap of the far data models. Include it with ARENA_Q
 * defined as the qualifier of the arena's pointers (__far or __near).
 *
 * An arena is a list of blocks ended by a 0 word. Each block starts with
 * a word: its size in bytes, that word included, which is even, plus 1
 * while it is in use. Free blocks next to each other are merged when an
 * allocation passes over them; allocation is first fit.
 */

#include <malloc.h>
#include <stdint.h>
#include <stddef.h>

#define ARENA_WORD(p) (*(uint16_t ARENA_Q *)(p))

/* The block size for n bytes, or 0 if it does not fit in a segment. */
static uint16_t
arena_need(size_t n)
{
    if (n > 0xffe0u)
        return 0;
    uint16_t need = ((uint16_t)n + 3u) & ~1u;
    return need < 4 ? 4 : need;
}

/* Makes an arena of size bytes (even, at least 4) at p. */
static void
arena_init(char ARENA_Q *p, uint16_t size)
{
    ARENA_WORD(p) = size - 2;
    ARENA_WORD(p + size - 2) = 0;
}

/* Merges the free blocks after the block at p into it. Returns its size. */
static uint16_t
arena_merge(char ARENA_Q *p)
{
    uint16_t h = ARENA_WORD(p), size = h & ~1u, next;
    while ((next = ARENA_WORD(p + size)) != 0 && !(next & 1))
        size += next;
    ARENA_WORD(p) = size | (h & 1);
    return size;
}

/* Marks the block at p, of size bytes, in use with need bytes, and
 * returns what is left as a free block. */
static void
arena_take(char ARENA_Q *p, uint16_t size, uint16_t need)
{
    if (size - need >= 4) {
        ARENA_WORD(p + need) = size - need;
        size = need;
    }
    ARENA_WORD(p) = size | 1;
}

/* A block of need bytes from the arena at p, or NULL. */
static void ARENA_Q *
arena_alloc(char ARENA_Q *p, uint16_t need)
{
    for (uint16_t h; (h = ARENA_WORD(p)) != 0; p += h & ~1u) {
        if (h & 1)
            continue;
        h = arena_merge(p);
        if (h >= need) {
            arena_take(p, h, need);
            return p + 2;
        }
    }
    return NULL;
}

static void
arena_free(void ARENA_Q *q)
{
    ARENA_WORD((char ARENA_Q *)q - 2) &= ~1u;
}

/* The bytes a block can hold. */
static size_t
arena_size(void ARENA_Q *q)
{
    return (ARENA_WORD((char ARENA_Q *)q - 2) & ~1u) - 2;
}

/* Resizes the block q to need bytes where it is. Returns 0 if the free
 * space after it is too small. */
static int
arena_resize(void ARENA_Q *q, uint16_t need)
{
    char ARENA_Q *p = (char ARENA_Q *)q - 2;
    uint16_t      size = arena_merge(p);
    if (size < need)
        return 0;
    arena_take(p, size, need);
    return 1;
}

/* The offset of an arena pointer in its segment. */
#define ARENA_OFF(p) ((uint16_t)(uint32_t)(p))

/* Check the blocks of the arena at p: each block must end before the end
 * of the segment. Returns _HEAPOK or _HEAPBADNODE. */
static inline int
arena_check(char ARENA_Q *p)
{
    for (uint16_t h; (h = ARENA_WORD(p)) != 0; p += h & ~1u) {
        uint16_t size = h & ~1u;
        if (size < 2 || (uint16_t)(ARENA_OFF(p) + size) < ARENA_OFF(p))
            return _HEAPBADNODE;
    }
    return _HEAPOK;
}

/* Fills the free blocks of the arena at p (checked) with the byte fill. */
static inline void
arena_fill(char ARENA_Q *p, unsigned fill)
{
    for (uint16_t h; (h = ARENA_WORD(p)) != 0; p += h & ~1u)
        if (!(h & 1))
            for (uint16_t i = 2; i < h; i++)
                p[i] = (char)fill;
}

/* The block of the arena at p after the data q, or the first block when q
 * is NULL. Returns the data of that block, or NULL at the end of the
 * arena. Sets *bad when q is not a block of the arena. */
static inline void ARENA_Q *
arena_next(char ARENA_Q *p, void ARENA_Q *q, int *bad)
{
    if (q) {
        char ARENA_Q *b = p;
        for (uint16_t h; (h = ARENA_WORD(b)) != 0; b += h & ~1u)
            if (b + 2 == (char ARENA_Q *)q)
                break;
        if (b + 2 != (char ARENA_Q *)q || ARENA_WORD(b) == 0) {
            *bad = 1;
            return NULL;
        }
        p = b + (ARENA_WORD(b) & ~1u);
    }
    return ARENA_WORD(p) ? p + 2 : NULL;
}

/* Fills in *hi for the data q of a block of an arena. */
static inline void
arena_info(void ARENA_Q *q, struct _heapinfo *hi)
{
    uint16_t h = ARENA_WORD((char ARENA_Q *)q - 2);
    hi->_pentry = (int __far *)(void __far *)q;
    hi->_size = (h & ~1u) - 2;
    hi->_useflag = (h & 1) ? _USEDENTRY : _FREEENTRY;
}

/* The bytes that the free blocks of the arena at p hold: in all (*total),
 * the largest one (*largest), and the number of blocks of need bytes that
 * fit (*count). Merges the free blocks. */
static inline void
arena_stats(char ARENA_Q *p, uint16_t need, size_t *total, size_t *largest, unsigned *count)
{
    for (uint16_t h; (h = ARENA_WORD(p)) != 0; p += h & ~1u) {
        if (h & 1)
            continue;
        h = arena_merge(p);
        *total += h - 2;
        if ((size_t)(h - 2) > *largest)
            *largest = h - 2;
        if (need)
            *count += h / need;
    }
}
