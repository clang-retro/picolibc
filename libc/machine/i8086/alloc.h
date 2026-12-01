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

/* <alloc.h> of Turbo C and Borland C++: the heaps. */

#ifndef _ALLOC_H_
#define _ALLOC_H_

#include <sys/cdefs.h>
#include <malloc.h>
#include <stdlib.h>
#include <unistd.h>

_BEGIN_STD_C

/* Set the end of the heap of malloc to __addr. Return 0, or -1 and set
 * errno. */
int           brk(void *__addr);
/* Return the bytes of the heap of malloc that are not given out yet: the
 * room from the end of the heap to its limit. */
unsigned long coreleft(void);
/* Return the bytes of the largest free block of DOS memory. */
unsigned long farcoreleft(void);

/* The far heap of Turbo C, on the far heap of this library (_fmalloc).
 * A block is at most 0xffe0 bytes: use halloc for larger ones. */
static __inline__ void __far *
farmalloc(unsigned long __n)
{
    return __n > 0xffe0UL ? (void __far *)0 : _fmalloc((size_t)__n);
}

static __inline__ void __far *
farcalloc(unsigned long __n, unsigned long __size)
{
    return __n * __size > 0xffe0UL ? (void __far *)0 : _fcalloc((size_t)__n, (size_t)__size);
}

static __inline__ void __far *
farrealloc(void __far *__p, unsigned long __n)
{
    return __n > 0xffe0UL ? (void __far *)0 : _frealloc(__p, (size_t)__n);
}

static __inline__ void
farfree(void __far *__p)
{
    _ffree(__p);
}

/* The heap checks of Borland C. _HEAPOK, _HEAPEMPTY, _HEAPEND, _FREEENTRY
 * and _USEDENTRY are those of <malloc.h>, with the values of Microsoft
 * C; the other results are these. */
#define _HEAPCORRUPT (-7) /* the heap is bad */
#define _BADNODE     (-8) /* the pointer is not a block */
#define _BADVALUE    (-9) /* a free block holds a byte other than the fill */

/* A block of the heap of malloc, for heapwalk. */
struct heapinfo {
    void        *ptr;    /* the block, or NULL to start */
    unsigned int size;   /* the bytes of the block */
    int          in_use; /* 1 when it is in use */
};
/* A block of the far heap, for farheapwalk. */
struct farheapinfo {
    void __far   *ptr;
    unsigned long size;
    int           in_use;
};

/* The heap of malloc. */
int heapcheck(void);
int heapcheckfree(unsigned int __fill);
int heapchecknode(void *__node);
int heapfillfree(unsigned int __fill);
int heapwalk(struct heapinfo *__hi);
/* The far heap (_fmalloc). */
int farheapcheck(void);
int farheapcheckfree(unsigned int __fill);
int farheapchecknode(void __far *__node);
int farheapfillfree(unsigned int __fill);
int farheapwalk(struct farheapinfo *__hi);

_END_STD_C

#endif /* _ALLOC_H_ */
