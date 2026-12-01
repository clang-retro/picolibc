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
 * The far heap: _fmalloc, _fcalloc, _frealloc, _ffree and _fmsize, as in
 * Open Watcom and Microsoft C. With far data (compact, large and huge)
 * it is the heap of malloc. With near data (tiny, small and medium) it is
 * memory outside DGROUP: segments from DOS (__msdos_alloc_paras) or from
 * Windows (GlobalAlloc), of 8 KiB or more, each an arena (arena.h). A
 * block is at most 64 KiB less a few bytes; halloc gives larger ones.
 */

#include "local-msdos.h"
#include <alloc.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#ifdef __I86_NEAR_DATA__

#define ARENA_Q __far
#include "arena.h"

#define MK(seg, off) ((char __far *)(((uint32_t)(seg) << 16) | (off)))
#define SEG(p)       ((uint16_t)((uint32_t)(const void __far *)(p) >> 16))

/* The size of a new segment for the heap. */
#define GROW 0x2000u

/* The first segment. Each one starts with the segment of the next, or 0;
 * its arena follows. */
static uint16_t first;

/* A new segment of size bytes (even), or 0. */
static uint16_t
new_segment(uint16_t size)
{
#ifdef __WINDOWS__
    uint16_t h = GlobalAlloc(0 /* GMEM_FIXED */, size);
    return h ? SEG(GlobalLock(h)) : 0;
#else
    return __msdos_alloc_paras((uint16_t)(((uint32_t)size + 15) >> 4));
#endif
}

void __far *
_fmalloc(size_t n)
{
    uint16_t need = arena_need(n);
    if (!need) {
        errno = ENOMEM;
        return NULL;
    }
    for (uint16_t seg = first; seg; seg = ARENA_WORD(MK(seg, 0))) {
        void __far *q = arena_alloc(MK(seg, 2), need);
        if (q)
            return q;
    }
    /* The link word, the block and the end of the arena. */
    uint16_t size = need + 4;
    uint16_t seg = 0;
    if (size < GROW)
        seg = new_segment(GROW);
    if (seg)
        size = GROW;
    else
        seg = new_segment(size);
    if (!seg) {
        errno = ENOMEM;
        return NULL;
    }
    char __far *base = MK(seg, 0);
    ARENA_WORD(base) = first;
    first = seg;
    arena_init(base + 2, size - 2);
    return arena_alloc(base + 2, need);
}

void
_ffree(void __far *p)
{
    if (p)
        arena_free(p);
}

size_t
_fmsize(void __far *p)
{
    return arena_size(p);
}

void __far *
_frealloc(void __far *p, size_t n)
{
    if (!p)
        return _fmalloc(n);
    if (!n) {
        _ffree(p);
        return NULL;
    }
    uint16_t need = arena_need(n);
    if (!need) {
        errno = ENOMEM;
        return NULL;
    }
    if (arena_resize(p, need))
        return p;
    void __far *q = _fmalloc(n);
    if (q) {
        _fmemcpy(q, p, arena_size(p));
        _ffree(p);
    }
    return q;
}

/* Resize the block P to N bytes where it is. */
void __far *
_fexpand(void __far *p, size_t n)
{
    uint16_t need = arena_need(n);
    if (!p || !need || !arena_resize(p, need)) {
        errno = ENOMEM;
        return NULL;
    }
    return p;
}

/* Check the far heap: the arena of each segment. */
int
_fheapchk(void)
{
    if (!first)
        return _HEAPEMPTY;
    for (uint16_t seg = first; seg; seg = ARENA_WORD(MK(seg, 0)))
        if (arena_check(MK(seg, 2)) != _HEAPOK)
            return _HEAPBADNODE;
    return _HEAPOK;
}

/* Check the far heap and fill its free blocks with the byte FILL. */
int
_fheapset(unsigned int fill)
{
    int r = _fheapchk();
    if (r == _HEAPOK)
        for (uint16_t seg = first; seg; seg = ARENA_WORD(MK(seg, 0)))
            arena_fill(MK(seg, 2), fill);
    return r;
}

/* Give the block after hi->_pentry, or the first block, in *HI. The walk
 * goes through the segments in the order of the list. */
int
_fheapwalk(struct _heapinfo *hi)
{
    if (!first)
        return _HEAPEMPTY;
    uint16_t    seg = first;
    int         bad = 0;
    void __far *q;
    if (hi->_pentry) {
        seg = SEG(hi->_pentry);
        uint16_t s = first;
        while (s && s != seg)
            s = ARENA_WORD(MK(s, 0));
        if (!s)
            return _HEAPBADPTR;
        q = arena_next(MK(seg, 2), (void __far *)hi->_pentry, &bad);
    } else
        q = arena_next(MK(seg, 2), NULL, &bad);
    if (bad)
        return _HEAPBADPTR;
    while (!q) {
        seg = ARENA_WORD(MK(seg, 0));
        if (!seg)
            return _HEAPEND;
        q = arena_next(MK(seg, 2), NULL, &bad);
    }
    arena_info(q, hi);
    return _HEAPOK;
}

/* Give the segments that have no block in use back to DOS. Return 0, or
 * -1 when the heap is bad. */
int
_fheapmin(void)
{
    if (_fheapchk() == _HEAPBADNODE)
        return -1;
#ifndef __WINDOWS__
    uint16_t __far *link = &first;
    for (uint16_t seg; (seg = *link) != 0;) {
        char __far *a = MK(seg, 2);
        uint16_t    size = arena_merge(a);
        if (!(ARENA_WORD(a) & 1) && ARENA_WORD(a + size) == 0) {
            *link = ARENA_WORD(MK(seg, 0));
            struct __msdos_regs r = { .ax = 0x4900, .es = seg };
            __msdos_int21(&r);
        } else
            link = &ARENA_WORD(MK(seg, 0));
    }
#endif
    return 0;
}

#else

/* With far data, the far heap is the heap of malloc. */

void __far *
_fmalloc(size_t n)
{
    return malloc(n);
}

void
_ffree(void __far *p)
{
    free((void *)p);
}

size_t
_fmsize(void __far *p)
{
    return malloc_usable_size((void *)p);
}

void __far *
_frealloc(void __far *p, size_t n)
{
    return realloc((void *)p, n);
}

/* The far heap is the heap of malloc: see heapwalk.c. */
void __far *
_fexpand(void __far *p, size_t n)
{
    return _expand((void *)p, n);
}

int
_fheapchk(void)
{
    return _heapchk();
}

int
_fheapset(unsigned int fill)
{
    return _heapset(fill);
}

int
_fheapwalk(struct _heapinfo *hi)
{
    return _heapwalk(hi);
}

int
_fheapmin(void)
{
    return _heapmin();
}

#endif

void __far *
_fcalloc(size_t n, size_t size)
{
    if (size && n > (size_t)-1 / size) {
        errno = ENOMEM;
        return NULL;
    }
    void __far *p = _fmalloc(n * size);
    return p ? _fmemset(p, 0, n * size) : NULL;
}

/* Borland C: check the far heap. Return _HEAPOK, _HEAPEMPTY or
 * _HEAPCORRUPT. */
int
farheapcheck(void)
{
    int r = _fheapchk();
    return r == _HEAPOK || r == _HEAPEMPTY ? r : _HEAPCORRUPT;
}

/* Borland C: give the block after hi->ptr, or the first block, in *HI. */
int
farheapwalk(struct farheapinfo *hi)
{
    struct _heapinfo m = { (int __far *)hi->ptr, 0, 0 };
    int              r = _fheapwalk(&m);
    if (r == _HEAPOK) {
        hi->ptr = m._pentry;
        hi->size = m._size;
        hi->in_use = m._useflag == _USEDENTRY;
    } else if (r != _HEAPEND && r != _HEAPEMPTY)
        r = _HEAPCORRUPT;
    return r;
}

/* Borland C: check the block NODE of the far heap. Return _USEDENTRY,
 * _FREEENTRY, _BADNODE, _HEAPEMPTY or _HEAPCORRUPT. */
int
farheapchecknode(void __far *node)
{
    int r = farheapcheck();
    if (r != _HEAPOK)
        return r;
    struct _heapinfo m = { NULL, 0, 0 };
    while (_fheapwalk(&m) == _HEAPOK)
        if ((void __far *)m._pentry == node)
            return m._useflag;
    return _BADNODE;
}

#ifdef __I86_NEAR_DATA__

/* Borland C: check the far heap, and that each free block holds only the
 * byte FILL. Return _HEAPOK, _HEAPEMPTY, _HEAPCORRUPT or _BADVALUE. */
int
farheapcheckfree(unsigned int fill)
{
    int r = farheapcheck();
    if (r != _HEAPOK)
        return r;
    struct _heapinfo m = { NULL, 0, 0 };
    while (_fheapwalk(&m) == _HEAPOK)
        if (m._useflag == _FREEENTRY)
            for (size_t i = 0; i < m._size; i++)
                if (((unsigned char __far *)m._pentry)[i] != (unsigned char)fill)
                    return _BADVALUE;
    return _HEAPOK;
}

/* Borland C: fill the free blocks of the far heap with the byte FILL. */
int
farheapfillfree(unsigned int fill)
{
    int r = farheapcheck();
    return r == _HEAPOK ? _fheapset(fill) : r;
}

#else

/* With far data the far heap is the heap of malloc. */
int
farheapcheckfree(unsigned int fill)
{
    return heapcheckfree(fill);
}

int
farheapfillfree(unsigned int fill)
{
    return heapfillfree(fill);
}

#endif
