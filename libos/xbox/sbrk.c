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

#include "local-xbox.h"
#include <stdint.h>
#include <string.h>
#include <unistd.h>

/*
 * The heap is one range of virtual memory, reserved the first time
 * malloc() needs memory and committed as it grows. picolibc's malloc
 * needs its memory in one piece. The range is _heapsize bytes if the
 * program defines it (long _heapsize = 16 << 20;), or else the free
 * memory less 4 MB, which stays for the stacks, the kernel and
 * MmAllocateContiguousMemory (for example the frame buffer).
 */
extern long  _heapsize __attribute__((weak));

static char *heap_base, *heap_brk, *heap_commit, *heap_end;

#define RESERVE  (4L << 20)
#define MIN_HEAP (1L << 20)
#define CHUNK    (64L << 10)

/* Reserve the heap. Return 0, or -1 with errno set. */
static int
reserve_heap(void)
{
    long size = (&_heapsize && _heapsize > 0) ? _heapsize : 0;
    if (size <= 0) {
        struct __xbox_mm_statistics st;
        memset(&st, 0, sizeof(st));
        st.length = sizeof(st);
        if (__XBOX_SUCCESS(MmQueryStatistics(&st)))
            size = (long)st.available_pages * 4096L - RESERVE;
        if (size < MIN_HEAP)
            size = MIN_HEAP;
    }
    void  *base = NULL;
    size_t len = ((size_t)size + 0xffff) & ~(size_t)0xffff;
    if (!__XBOX_SUCCESS(
            NtAllocateVirtualMemory(&base, 0, &len, __XBOX_MEM_RESERVE, __XBOX_PAGE_READWRITE))) {
        errno = ENOMEM;
        return -1;
    }
    heap_base = heap_brk = heap_commit = base;
    heap_end = heap_base + len;
    return 0;
}

void *
sbrk(ptrdiff_t incr)
{
    if (!heap_base && reserve_heap() < 0)
        return (void *)-1;
    char *old = heap_brk;
    if (incr < 0 ? -incr > heap_brk - heap_base : incr > heap_end - heap_brk) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *brk = heap_brk + incr;
    if (brk > heap_commit) {
        /* Commit in 64K steps. */
        char *top = heap_base + (((brk - heap_base) + CHUNK - 1) & ~(CHUNK - 1));
        if (top > heap_end)
            top = heap_end;
        void  *at = heap_commit;
        size_t len = (size_t)(top - heap_commit);
        if (!__XBOX_SUCCESS(
                NtAllocateVirtualMemory(&at, 0, &len, __XBOX_MEM_COMMIT, __XBOX_PAGE_READWRITE))) {
            errno = ENOMEM;
            return (void *)-1;
        }
        heap_commit = top;
    }
    heap_brk = brk;
    return old;
}
