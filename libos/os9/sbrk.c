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

#include "local-os9.h"
#include <unistd.h>

/*
 * The heap for picolibc's malloc, which needs its memory in one piece: one
 * block from the system (F$SRqMem), taken on the first call. The block has
 * _heapsize bytes when the program defines _heapsize. Otherwise it is the
 * largest free block less RESERVE bytes, which stay free for other
 * processes and for the system.
 */

#define RESERVE 65536L

/*
 * The extra bytes of the block for the first request. malloc asks for a
 * few more bytes after its first request to align its first chunk.
 */
#define BLOCK_SLACK 64L

/*
 * A weak definition, which a definition in the program replaces. 0 takes
 * the largest free block less RESERVE. (OS-9 code reaches data relative to
 * a6, so the address of an undefined weak variable is not NULL: a weak
 * definition is necessary.)
 */
long _heapsize __attribute__((weak)) = 0;

static char *heap_base, *heap_brk, *heap_end;

/*
 * Requests a memory block of size bytes (-1 for the largest free block)
 * with F$SRqMem. Returns 0 and sets *base and *got, or returns the OS-9
 * error code.
 */
static int
request(unsigned long size, char **base, unsigned long *got)
{
    struct __os9_regs r = { .d0 = size };
    int               err = __OS9_CALL(F_SRqMem, r);
    if (!err) {
        *base = r.a2;
        *got = r.d0;
    }
    return err;
}

/*
 * Takes the heap block from the system. min is the smallest size that is
 * necessary. Returns 0, or -1 with errno ENOMEM.
 */
static int
take_heap(unsigned long min)
{
    char         *base;
    unsigned long size;
    int           err;

    if (_heapsize > 0) {
        size = (unsigned long)_heapsize;
        if (size < min)
            size = min;
        err = request(size, &base, &size);
    } else {
        err = request((unsigned long)-1, &base, &size);
        if (!err && size >= min + RESERVE) {
            /* Give the largest block back and keep all of it but RESERVE. */
            struct __os9_regs r = { .d0 = size, .a2 = base };
            (void)__OS9_CALL(F_SRtMem, r);
            err = request(size - RESERVE, &base, &size);
        }
    }
    if (err || size < min) {
        if (err)
            __os9_error(err);
        errno = ENOMEM;
        return -1;
    }
    heap_base = heap_brk = base;
    heap_end = base + size;
    return 0;
}

/*
 * Moves the end of the heap by incr bytes and returns its old end, or
 * (void *)-1 with errno ENOMEM.
 */
void *
sbrk(ptrdiff_t incr)
{
    if (!heap_base &&
        take_heap(incr > 0 ? (unsigned long)incr + BLOCK_SLACK : BLOCK_SLACK) < 0)
        return (void *)-1;
    if (incr < 0 ? -incr > heap_brk - heap_base : incr > heap_end - heap_brk) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *old = heap_brk;
    heap_brk += incr;
    return old;
}
