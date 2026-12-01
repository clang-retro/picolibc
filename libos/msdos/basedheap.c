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

/* The based heaps of Microsoft C: _bheapseg makes a heap in a segment of
 * DOS memory, and _bmalloc and the other functions give blocks in it as
 * offsets (near pointers) in that segment. Each segment is an arena
 * (arena.h) from offset 0. A segment does not grow. */

#include "local-msdos.h"
#include <malloc.h>
#include <string.h>

#ifndef __WINDOWS__

#define ARENA_Q __far
#include "arena.h"

#define MK(seg, off) ((char __far *)(((uint32_t)(seg) << 16) | (uint16_t)(off)))
#define OFF(p)       ((void __near *)(uint16_t)(uint32_t)(void __far *)(p))

/* Make a based heap of SIZE bytes (at most 0xfff0). Return its segment,
 * or _NULLSEG and set errno. */
_segment
_bheapseg(size_t size)
{
    if (size < 16 || size > 0xfff0u) {
        errno = ENOMEM;
        return _NULLSEG;
    }
    uint16_t bytes = ((uint16_t)size + 15) & ~15u;
    uint16_t seg;
    if (__msdos_allocmem((uint16_t)(bytes >> 4), &seg)) {
        errno = ENOMEM;
        return _NULLSEG;
    }
    arena_init(MK(seg, 0), bytes);
    return (_segment)seg;
}

/* Give the based heap SEG back to DOS. Return 0, or -1 and set errno. */
int
_bfreeseg(_segment seg)
{
    struct __msdos_regs r = { .ax = 0x4900, .es = seg };
    if (__msdos_int21(&r))
        return __msdos_error(r.ax);
    return 0;
}

/* A block of N bytes in the based heap SEG, or _NULLOFF. */
void __near *
_bmalloc(_segment seg, size_t n)
{
    uint16_t    need = arena_need(n);
    void __far *q = need && seg ? arena_alloc(MK(seg, 0), need) : NULL;
    if (!q) {
        errno = ENOMEM;
        return _NULLOFF;
    }
    return OFF(q);
}

/* A block of N elements of SIZE bytes, zeroed, in SEG, or _NULLOFF. */
void __near *
_bcalloc(_segment seg, size_t n, size_t size)
{
    if (size && n > (size_t)-1 / size) {
        errno = ENOMEM;
        return _NULLOFF;
    }
    void __near *p = _bmalloc(seg, n * size);
    if (p != _NULLOFF)
        _fmemset(MK(seg, p), 0, n * size);
    return p;
}

/* Free the block P of SEG. */
void
_bfree(_segment seg, void __near *p)
{
    if (p != _NULLOFF && p)
        arena_free(MK(seg, p));
}

/* The bytes that the block P of SEG can hold. */
size_t
_bmsize(_segment seg, void __near *p)
{
    return arena_size(MK(seg, p));
}

/* Resize the block P of SEG to N bytes where it is, or return _NULLOFF. */
void __near *
_bexpand(_segment seg, void __near *p, size_t n)
{
    uint16_t need = arena_need(n);
    if (p == _NULLOFF || !need || !arena_resize(MK(seg, p), need)) {
        errno = ENOMEM;
        return _NULLOFF;
    }
    return p;
}

/* Resize the block P of SEG to N bytes, where it is or in a new block.
 * Return the block, or _NULLOFF (P stays). */
void __near *
_brealloc(_segment seg, void __near *p, size_t n)
{
    if (p == _NULLOFF || !p)
        return _bmalloc(seg, n);
    if (!n) {
        _bfree(seg, p);
        return _NULLOFF;
    }
    if (_bexpand(seg, p, n) != _NULLOFF)
        return p;
    void __near *q = _bmalloc(seg, n);
    if (q != _NULLOFF) {
        _fmemcpy(MK(seg, q), MK(seg, p), arena_size(MK(seg, p)));
        _bfree(seg, p);
    }
    return q;
}

/* Check the based heap SEG. */
int
_bheapchk(_segment seg)
{
    return seg ? arena_check(MK(seg, 0)) : _HEAPBADBEGIN;
}

/* Check the based heap SEG and fill its free blocks with the byte FILL. */
int
_bheapset(_segment seg, unsigned int fill)
{
    int r = _bheapchk(seg);
    if (r == _HEAPOK)
        arena_fill(MK(seg, 0), fill);
    return r;
}

/* Give the block of SEG after hi->_pentry, or the first block, in *HI. */
int
_bheapwalk(_segment seg, struct _heapinfo *hi)
{
    if (!seg)
        return _HEAPBADBEGIN;
    int         bad = 0;
    void __far *q = NULL;
    if (hi->_pentry) {
        if ((uint16_t)((uint32_t)(void __far *)hi->_pentry >> 16) != seg)
            return _HEAPBADPTR;
        q = (void __far *)hi->_pentry;
    }
    q = arena_next(MK(seg, 0), q, &bad);
    if (bad)
        return _HEAPBADPTR;
    if (!q)
        return _HEAPEND;
    arena_info(q, hi);
    return _HEAPOK;
}

/* Cut the free block at the end of the based heap SEG and give its
 * memory back to DOS. Return 0, or -1 when the heap is bad. */
int
_bheapmin(_segment seg)
{
    if (_bheapchk(seg) != _HEAPOK)
        return -1;
    char __far *p = MK(seg, 0), *last = NULL;
    for (uint16_t h; (h = ARENA_WORD(p)) != 0; p += h & ~1u) {
        if (h & 1)
            last = NULL;
        else {
            if (!last)
                last = p;
            /* Merge the free blocks after it. */
            h = arena_merge(p);
        }
    }
    if (last) {
        ARENA_WORD(last) = 0;
        uint16_t            end = (uint16_t)(uint32_t)last + 2;
        struct __msdos_regs r = { .ax = 0x4a00, .bx = (uint16_t)((end + 15u) >> 4), .es = seg };
        __msdos_int21(&r);
    }
    return 0;
}

#endif
