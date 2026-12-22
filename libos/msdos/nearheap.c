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
 * The near heap: _nmalloc, _ncalloc, _nrealloc, _nfree and _nmsize, as in
 * Open Watcom and Microsoft C. With near data (tiny, small and medium) it
 * is the heap of malloc, on DOS and 16-bit Windows. With far data it is in
 * DGROUP: on DOS and 16-bit OS/2 an arena (arena.h) in __msdos_near_heap,
 * whose size the program can set with _NEAR_HEAP_SIZE (nearheapsize.c has
 * the default, 4 KiB); on 16-bit Windows the local heap (LocalAlloc).
 */

/* 16-bit OS/2 with near data has no near heap functions: the
   thread-local copies of emutls.c come from malloc. */
#if !(defined(__OS2__) && defined(__I86_NEAR_DATA__))

#include "local-msdos.h"
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#ifdef __I86_NEAR_DATA__

void __near *
_nmalloc(size_t n)
{
    return malloc(n);
}

void
_nfree(void __near *p)
{
    free(p);
}

size_t
_nmsize(void __near *p)
{
    return malloc_usable_size(p);
}

void __near *
_nrealloc(void __near *p, size_t n)
{
    return realloc(p, n);
}

/* The near heap is the heap of malloc: see heapwalk.c. */
void __near *
_nexpand(void __near *p, size_t n)
{
    return _expand(p, n);
}

int
_nheapchk(void)
{
    return _heapchk();
}

int
_nheapset(unsigned int fill)
{
    return _heapset(fill);
}

int
_nheapwalk(struct _heapinfo *hi)
{
    return _heapwalk(hi);
}

int
_nheapmin(void)
{
    return _heapmin();
}

/* The free memory of the near heap, as __msdos_heap_stats. */
static void
stats(size_t size, size_t *total, size_t *largest, unsigned *count)
{
    __msdos_heap_stats(size, total, largest, count);
}

#elif defined(__WINDOWS__)

/* LMEM_FIXED blocks: the handle is the near pointer. */

void __near *
_nmalloc(size_t n)
{
    if (n > 0xffe0u) {
        errno = ENOMEM;
        return NULL;
    }
    uint16_t h = LocalAlloc(0 /* LMEM_FIXED */, n);
    if (!h)
        errno = ENOMEM;
    return (void __near *)h;
}

void
_nfree(void __near *p)
{
    if (p)
        LocalFree((uint16_t)p);
}

size_t
_nmsize(void __near *p)
{
    return LocalSize((uint16_t)p);
}

void __near *
_nrealloc(void __near *p, size_t n)
{
    if (!p)
        return _nmalloc(n);
    if (!n) {
        _nfree(p);
        return NULL;
    }
    uint16_t h = n > 0xffe0u ? 0 : LocalReAlloc((uint16_t)p, n, 2 /* LMEM_MOVEABLE */);
    if (!h)
        errno = ENOMEM;
    return (void __near *)h;
}

/* Resize the block P to N bytes where it is (LocalReAlloc without
 * LMEM_MOVEABLE). */
void __near *
_nexpand(void __near *p, size_t n)
{
    uint16_t h = !p || !n || n > 0xffe0u ? 0 : LocalReAlloc((uint16_t)p, n, 0);
    if (!h)
        errno = ENOMEM;
    return (void __near *)h;
}

/* The local heap belongs to Windows, which checks it: these functions
 * report a good heap with no blocks to walk. */
int
_nheapchk(void)
{
    return _HEAPOK;
}

int
_nheapset(unsigned int fill)
{
    (void)fill;
    return _HEAPOK;
}

int
_nheapwalk(struct _heapinfo *hi)
{
    (void)hi;
    return _HEAPEND;
}

/* Compact the local heap. */
int
_nheapmin(void)
{
    LocalCompact(0xffff);
    return 0;
}

/* The free memory of the near heap: Windows gives the largest free block
 * (LocalCompact). */
static void
stats(size_t size, size_t *total, size_t *largest, unsigned *count)
{
    *total = *largest = LocalCompact(0);
    *count = size ? (unsigned)(*largest / (size + 4)) : 0;
}

#else

#define ARENA_Q __near
#include "arena.h"

extern char __near  __msdos_near_heap[];
extern const size_t __msdos_near_heap_size;

static char __near *
heap(void)
{
    static char __near *arena;
    if (!arena && __msdos_near_heap_size >= 4) {
        arena = __msdos_near_heap;
        arena_init(arena, __msdos_near_heap_size & ~1u);
    }
    return arena;
}

void __near *
_nmalloc(size_t n)
{
    uint16_t     need = arena_need(n);
    char __near *a = heap();
    void __near *p = need && a ? arena_alloc(a, need) : NULL;
    if (!p)
        errno = ENOMEM;
    return p;
}

void
_nfree(void __near *p)
{
    if (p)
        arena_free(p);
}

size_t
_nmsize(void __near *p)
{
    return arena_size(p);
}

void __near *
_nrealloc(void __near *p, size_t n)
{
    if (!p)
        return _nmalloc(n);
    if (!n) {
        _nfree(p);
        return NULL;
    }
    uint16_t need = arena_need(n);
    if (need && arena_resize(p, need))
        return p;
    void __near *q = _nmalloc(n);
    if (q) {
        size_t old = arena_size(p);
        for (size_t i = 0; i < old; i++)
            ((char __near *)q)[i] = ((char __near *)p)[i];
        _nfree(p);
    }
    return q;
}

/* Resize the block P to N bytes where it is. */
void __near *
_nexpand(void __near *p, size_t n)
{
    uint16_t need = arena_need(n);
    if (!p || !need || !arena_resize(p, need)) {
        errno = ENOMEM;
        return NULL;
    }
    return p;
}

/* Check the near heap. */
int
_nheapchk(void)
{
    char __near *a = heap();
    return a ? arena_check(a) : _HEAPEMPTY;
}

/* Check the near heap and fill its free blocks with the byte FILL. */
int
_nheapset(unsigned int fill)
{
    int r = _nheapchk();
    if (r == _HEAPOK)
        arena_fill(heap(), fill);
    return r;
}

/* Give the block after hi->_pentry, or the first block, in *HI. */
int
_nheapwalk(struct _heapinfo *hi)
{
    char __near *a = heap();
    if (!a)
        return _HEAPEMPTY;
    int          bad = 0;
    void __near *q = NULL;
    if (hi->_pentry) {
        if ((uint16_t)((uint32_t)(void __far *)hi->_pentry >> 16)
            != (uint16_t)((uint32_t)(void __far *)a >> 16))
            return _HEAPBADPTR;
        q = (void __near *)(uint16_t)(uint32_t)(void __far *)hi->_pentry;
    }
    q = arena_next(a, q, &bad);
    if (bad)
        return _HEAPBADPTR;
    if (!q)
        return _HEAPEND;
    arena_info(q, hi);
    return _HEAPOK;
}

/* The near heap is an array: it has no memory to give back. */
int
_nheapmin(void)
{
    return _nheapchk() == _HEAPBADNODE ? -1 : 0;
}

/* The free memory of the near heap. */
static void
stats(size_t size, size_t *total, size_t *largest, unsigned *count)
{
    char __near *a = heap();
    *total = *largest = 0;
    *count = 0;
    if (a)
        arena_stats(a, arena_need(size), total, largest, count);
}

#endif

void __near *
_ncalloc(size_t n, size_t size)
{
    if (size && n > (size_t)-1 / size) {
        errno = ENOMEM;
        return NULL;
    }
    size_t       bytes = n * size;
    char __near *p = _nmalloc(bytes);
    if (p)
        for (size_t i = 0; i < bytes; i++)
            p[i] = 0;
    return p;
}

/* About how many blocks of SIZE bytes the near heap can still give. */
unsigned int
_freect(size_t size)
{
    size_t   total, largest;
    unsigned count;
    stats(size, &total, &largest, &count);
    return count;
}

/* About how many bytes the near heap can still give. */
size_t
_memavl(void)
{
    size_t   total, largest;
    unsigned count;
    stats(0, &total, &largest, &count);
    return total;
}

/* The largest block that the near heap can give. */
size_t
_memmax(void)
{
    size_t   total, largest;
    unsigned count;
    stats(0, &total, &largest, &count);
    return largest;
}

#endif
