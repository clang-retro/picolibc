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
 * Memory maps on FreeBSD, NetBSD and OpenBSD.
 */

#include "bsd-unix.h"
#include <stdlib.h>
#include <sys/mman.h>

/* Map a file or anonymous memory (bsd-file.c). */
void *__bsd_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);

/* The kernel mmap flags. */
#define K_MAP_SHARED  0x0001
#define K_MAP_PRIVATE 0x0002
#define K_MAP_FIXED   0x0010
#define K_MAP_ANON    0x1000
#define K_MAP_STACK   0x4000 /* OpenBSD */

/* Map a file or anonymous memory. The PROT_ values are the same. */
void *
mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    long k = 0;
    if (flags & MAP_SHARED)
        k |= K_MAP_SHARED;
    if (flags & MAP_PRIVATE)
        k |= K_MAP_PRIVATE;
    if (flags & MAP_FIXED)
        k |= K_MAP_FIXED;
    if (flags & MAP_ANONYMOUS) {
        k |= K_MAP_ANON;
        fd = -1;
    }
#ifdef __OpenBSD__
    /* OpenBSD 6.4 and later stop a program whose stack pointer is not in
     * MAP_STACK memory. */
    if ((flags & MAP_STACK) && OB(201811))
        k |= K_MAP_STACK;
#endif
    return __bsd_mmap(addr, len, prot, (int)k, fd, off);
}

/* Remove a map. */
int
munmap(void *addr, size_t len)
{
    return (int)bsd_call2(73, addr, len);
}

/* Change the protection of memory. */
int
mprotect(void *addr, size_t len, int prot)
{
    return (int)bsd_call3(74, addr, len, prot);
}

/* Write the changed pages of a map to its file. */
int
msync(void *addr, size_t len, int flags)
{
    long k = 0;
#if defined(__FreeBSD__)
    /* MS_SYNC is 0. */
    if (flags & MS_ASYNC)
        k |= 1;
    if (flags & MS_INVALIDATE)
        k |= 2;
    return (int)bsd_call3(65, addr, len, k);
#elif defined(__NetBSD__)
    if (flags & MS_ASYNC)
        k |= 1;
    if (flags & MS_INVALIDATE)
        k |= 2;
    if (flags & MS_SYNC)
        k |= 4;
    if (NB(1, 3))
        return (int)bsd_call3(277, addr, len, k);
    return (int)bsd_call2(65, addr, len);
#else
    if (flags & MS_ASYNC)
        k |= 1;
    if (flags & MS_SYNC)
        k |= 2;
    if (flags & MS_INVALIDATE)
        k |= 4;
    return (int)bsd_call3(256, addr, len, k);
#endif
}

/* The mlockall calls. */
#if defined(__FreeBSD__)
#define SYS_mlockall 324
#elif defined(__NetBSD__)
#define SYS_mlockall 242
#else
#define SYS_mlockall 271
#endif

/* Lock pages in memory. */
int
mlock(const void *addr, size_t len)
{
    return (int)bsd_call2(203, addr, len);
}

/* Unlock pages. */
int
munlock(const void *addr, size_t len)
{
    return (int)bsd_call2(204, addr, len);
}

/* Lock all the pages of the process. The MCL_ values are the same. */
int
mlockall(int flags)
{
    return (int)bsd_call1(SYS_mlockall, flags);
}

/* Unlock all the pages of the process. */
int
munlockall(void)
{
    return (int)bsd_call0(SYS_mlockall + 1);
}

/* The first words of a thread stack that came from malloc. */
#define STACK_MAGIC 0x5354414bUL

/* Get memory for a thread stack. */
void *
__unix_stack_alloc(size_t size)
{
    void *p
        = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
    unsigned long *m;
    if (p != MAP_FAILED)
        return p;
    /* Use the heap if the kernel cannot map memory. The first two words
     * of the stack (its lowest addresses) mark it. */
    m = malloc(size);
    if (!m)
        return NULL;
    m[0] = STACK_MAGIC;
    m[1] = (unsigned long)(uintptr_t)m;
    return m;
}

/* Give back the memory of a thread stack. */
void
__unix_stack_free(void *stack, size_t size)
{
    unsigned long *m = stack;
    if (m[0] == STACK_MAGIC && m[1] == (unsigned long)(uintptr_t)m)
        free(m);
    else
        munmap(stack, size);
}
