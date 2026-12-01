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

/* Check, fill, walk, trim and resize in place the heap of malloc:
 * _heapchk, _heapset, _heapwalk, _heapmin and _expand of Microsoft C,
 * heapcheck and the other heap functions of Borland C (<alloc.h>), and
 * the statistics of _memavl and the others.
 *
 * The heap is the memory from __malloc_sbrk_start to __malloc_sbrk_top,
 * which sbrk gives in one piece on DOS. It is a row of chunks. Each one
 * starts with its size, with bit 0 set while it is free (see
 * libc/stdlib/local-malloc.h); the free ones are also in
 * __malloc_free_list, in address order. On 16-bit Windows with far data
 * the heap can go on in more segments, and these functions see only the
 * chunks of the first one. */

#include "local-msdos.h"
/* local-malloc.h defines _DEFAULT_SOURCE again; <sys/cdefs.h> has defined it
 * already. The second definition has no effect. */
#undef _DEFAULT_SOURCE
#include "../../libc/stdlib/local-malloc.h"
#include <alloc.h>

/* The first chunk, or NULL when malloc has no memory yet. */
static chunk_t *
first_chunk(void)
{
    return __malloc_sbrk_start ? blob_to_chunk(__malloc_sbrk_start) : NULL;
}

/* Whether C, a chunk inside the heap, ends inside the heap too. */
static bool
chunk_good(chunk_t *c)
{
    size_t s = _size(c);
    return s >= MALLOC_CHUNK_MIN && (s & (MALLOC_HEAD_ALIGN - 1)) == 0
        && (size_t)(__malloc_sbrk_top - (char *)chunk_to_blob(c)) >= s;
}

/* Whether C is the start of a chunk of the heap. */
static bool
is_chunk(chunk_t *c)
{
    chunk_t *p = first_chunk();
    if (!p)
        return false;
    for (; (char *)chunk_to_blob(p) < __malloc_sbrk_top; p = chunk_after(p)) {
        if (!chunk_good(p))
            return false;
        if (p == c)
            return true;
    }
    return false;
}

/* Check the heap of malloc. Return _HEAPOK, _HEAPEMPTY, _HEAPBADBEGIN or
 * _HEAPBADNODE. */
int
_heapchk(void)
{
    chunk_t *c = first_chunk();
    if (!c)
        return _HEAPEMPTY;
    if ((char *)__malloc_sbrk_top < __malloc_sbrk_start)
        return _HEAPBADBEGIN;
    size_t nfree = 0;
    for (; (char *)chunk_to_blob(c) < __malloc_sbrk_top; c = chunk_after(c)) {
        if (!chunk_good(c))
            return _HEAPBADNODE;
        if (_is_free(c))
            nfree++;
    }
    /* Each chunk of the free list is a free chunk of the heap, in address
     * order, and the list has all the free chunks. */
    chunk_t *prev = NULL;
    for (c = __malloc_free_list; c; prev = c, c = c->next) {
        if (nfree-- == 0 || (char *)chunk_to_blob(c) < __malloc_sbrk_start
            || (char *)chunk_to_blob(c) >= __malloc_sbrk_top || !_is_free(c) || c <= prev)
            return _HEAPBADNODE;
    }
    return nfree ? _HEAPBADNODE : _HEAPOK;
}

/* Check the heap of malloc and fill the free chunks with the byte FILL.
 * The link of the free list in each free chunk stays. */
int
_heapset(unsigned int fill)
{
    int r = _heapchk();
    if (r != _HEAPOK)
        return r;
    for (chunk_t *c = __malloc_free_list; c; c = c->next)
        memset((char *)c + sizeof(chunk_t), (int)fill, chunk_usable(c) - sizeof(chunk_t));
    return _HEAPOK;
}

/* Give the chunk after hi->_pentry (or the first chunk when it is NULL)
 * in *HI. Return _HEAPOK, _HEAPEND at the end, _HEAPEMPTY, _HEAPBADPTR
 * or _HEAPBADNODE. */
int
_heapwalk(struct _heapinfo *hi)
{
    chunk_t *c = first_chunk();
    if (!c)
        return _HEAPEMPTY;
    if (hi->_pentry) {
        chunk_t *p = ptr_to_chunk((void *)hi->_pentry);
        if (!is_chunk(p))
            return _HEAPBADPTR;
        c = chunk_after(p);
    }
    if ((char *)chunk_to_blob(c) >= __malloc_sbrk_top)
        return _HEAPEND;
    if (!chunk_good(c))
        return _HEAPBADNODE;
    hi->_pentry = (int __far *)(void __far *)chunk_to_ptr(c);
    hi->_size = chunk_usable(c);
    hi->_useflag = _is_free(c) ? _FREEENTRY : _USEDENTRY;
    return _HEAPOK;
}

/* Give the free chunk at the end of the heap back with sbrk. Return 0,
 * or -1 when the heap is bad. */
int
_heapmin(void)
{
    if (_heapchk() == _HEAPBADNODE)
        return -1;
    MALLOC_LOCK;
    chunk_t **p = &__malloc_free_list, *c;
    while ((c = *p) != NULL && c->next)
        p = &c->next;
    if (c && (char *)chunk_end(c) == __malloc_sbrk_top && (char *)__malloc_sbrk_top == sbrk(0)) {
        size_t size = _size(c);
        if (sbrk(-(ptrdiff_t)size) != (void *)-1) {
            *p = NULL;
            __malloc_sbrk_top -= size;
            if (__malloc_sbrk_top == __malloc_sbrk_start)
                __malloc_sbrk_start = NULL;
        }
    }
    MALLOC_UNLOCK;
    return 0;
}

/* Take the free chunk after the chunk P into it when the two hold
 * NEW_SIZE bytes. */
static bool
grow_adjacent(chunk_t *p, size_t old_size, size_t new_size)
{
    chunk_t *after = chunk_after(p);
    for (chunk_t **l = &__malloc_free_list, *r; (r = *l) != NULL; l = &r->next) {
        if (r == after) {
            if (old_size + _size(r) < new_size)
                return false;
            *l = r->next;
            _set_size(p, old_size + _size(r));
            return true;
        }
        if (p < r)
            break;
    }
    return false;
}

/* Resize the block PTR of malloc to SIZE bytes where it is. Return PTR,
 * or NULL when the memory after it is in use. */
void *
_expand(void *ptr, size_t size)
{
    if (!ptr || size > MALLOC_ALLOC_MAX || _is_free(ptr_to_chunk(ptr))) {
        errno = ENOMEM;
        return NULL;
    }
    chunk_t *c = ptr_to_chunk(ptr);
    size_t   new_size = chunk_size(size);
    size_t   old_size = _size(c);
    if (new_size > old_size) {
        MALLOC_LOCK;
        bool ok = __malloc_grow_chunk(c, new_size) || grow_adjacent(c, old_size, new_size);
        MALLOC_UNLOCK;
        if (!ok) {
            errno = ENOMEM;
            return NULL;
        }
        old_size = _size(c);
    }
    if (old_size - new_size >= MALLOC_CHUNK_MIN) {
        _set_size(c, new_size);
        make_free_chunk(chunk_after(c), old_size - new_size);
    }
    return ptr;
}

/* The free memory of the heap of malloc: the bytes of the free chunks
 * and of the memory sbrk can still give (*TOTAL), the largest block
 * (*LARGEST), and the number of blocks of SIZE bytes that fit (*COUNT). */
void
__msdos_heap_stats(size_t size, size_t *total, size_t *largest, unsigned *count)
{
    size_t   need = chunk_size(size);
    size_t   top = 0;
    chunk_t *c;
    *total = *largest = 0;
    *count = 0;
    for (c = __malloc_free_list; c; c = c->next) {
        size_t s = _size(c);
        *total += malloc_size(s);
        *count += s / need;
        if (malloc_size(s) > *largest)
            *largest = malloc_size(s);
        if ((char *)chunk_end(c) == __malloc_sbrk_top)
            top = s;
    }
    /* The memory that sbrk can still give, which the last free chunk
     * grows into. */
    size_t room = (size_t)(__msdos_heap_end - __msdos_brk);
    *total += room;
    *count += (top % need + room) / need;
    if (top + room > MALLOC_HEAD_SIZE && malloc_size(top + room) > *largest)
        *largest = malloc_size(top + room);
}

/* Borland C: check the heap of malloc. Return _HEAPOK, _HEAPEMPTY or
 * _HEAPCORRUPT. */
int
heapcheck(void)
{
    int r = _heapchk();
    return r == _HEAPOK || r == _HEAPEMPTY ? r : _HEAPCORRUPT;
}

/* Borland C: check the heap, and that each free block holds only the byte
 * FILL (after the link of the free list). Return _HEAPOK, _HEAPEMPTY,
 * _HEAPCORRUPT or _BADVALUE. */
int
heapcheckfree(unsigned int fill)
{
    int r = heapcheck();
    if (r != _HEAPOK)
        return r;
    for (chunk_t *c = __malloc_free_list; c; c = c->next) {
        unsigned char *b = (unsigned char *)c + sizeof(chunk_t);
        for (size_t i = sizeof(chunk_t); i < chunk_usable(c); i++)
            if (*b++ != (unsigned char)fill)
                return _BADVALUE;
    }
    return _HEAPOK;
}

/* Borland C: check the block NODE. Return _USEDENTRY, _FREEENTRY,
 * _BADNODE, _HEAPEMPTY or _HEAPCORRUPT. */
int
heapchecknode(void *node)
{
    int r = heapcheck();
    if (r != _HEAPOK)
        return r;
    chunk_t *c = ptr_to_chunk(node);
    if (!is_chunk(c))
        return _BADNODE;
    return _is_free(c) ? _FREEENTRY : _USEDENTRY;
}

/* Borland C: fill the free blocks with the byte FILL. Return _HEAPOK,
 * _HEAPEMPTY or _HEAPCORRUPT. */
int
heapfillfree(unsigned int fill)
{
    int r = heapcheck();
    if (r != _HEAPOK)
        return r;
    return _heapset(fill);
}

/* Borland C: give the block after hi->ptr (or the first block when it is
 * NULL) in *HI. Return _HEAPOK, _HEAPEND, _HEAPEMPTY or _HEAPCORRUPT. */
int
heapwalk(struct heapinfo *hi)
{
    /* A null near pointer must stay null as a far pointer. */
    struct _heapinfo m = { hi->ptr ? (int __far *)(void __far *)hi->ptr : NULL, 0, 0 };
    int              r = _heapwalk(&m);
    if (r == _HEAPOK) {
        hi->ptr = (void *)m._pentry;
        hi->size = m._size;
        hi->in_use = m._useflag == _USEDENTRY;
    } else if (r != _HEAPEND && r != _HEAPEMPTY)
        r = _HEAPCORRUPT;
    return r;
}
