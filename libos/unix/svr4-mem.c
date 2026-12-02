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

#include "svr4.h"
#include <fcntl.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

/*
 * Memory maps on IRIX and Solaris. Old releases of both systems do not
 * have MAP_ANON, so an anonymous map is a private map of /dev/zero.
 */

#define K_MAP_SHARED  0x001
#define K_MAP_PRIVATE 0x002
#define K_MAP_FIXED   0x010
#define K_MAP_NEW     0x80000000 /* Solaris: return the address */

/* The descriptor of /dev/zero, opened at the first anonymous map. */
static int zero_fd = -1;

/* Map a file or anonymous memory. */
void *
mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    long k = 0;
    long r;

    if (flags & MAP_SHARED)
        k |= K_MAP_SHARED;
    if (flags & MAP_PRIVATE)
        k |= K_MAP_PRIVATE;
    if (flags & MAP_FIXED)
        k |= K_MAP_FIXED;
#if SVR4_SOLARIS
    k |= K_MAP_NEW;
#endif
    if (flags & MAP_ANONYMOUS) {
        if (zero_fd < 0) {
            int z = open("/dev/zero", O_RDWR);
            if (z < 0)
                return MAP_FAILED;
            fcntl(z, F_SETFD, FD_CLOEXEC);
            zero_fd = z;
        }
        fd = zero_fd;
        off = 0;
    }
    r = svr4_call6(SYS_mmap, addr, len, prot, k, fd, (svr4_reg_t)off);
    if (r == -1)
        return MAP_FAILED;
    return (void *)(intptr_t)r;
}

/* Remove a map. */
int
munmap(void *addr, size_t len)
{
    return (int)svr4_call2(SYS_munmap, addr, len);
}

/* Change the protection of a map. */
int
mprotect(void *addr, size_t len, int prot)
{
    return (int)svr4_call3(SYS_mprotect, addr, len, prot);
}

/* The memcntl commands of Solaris. */
#define MC_SYNC       1
#define MC_LOCK       2
#define MC_UNLOCK     3
#define MC_LOCKAS     5
#define MC_UNLOCKAS   6

#if SVR4_SOLARIS
/* Call memcntl(addr, len, cmd, arg, attr, mask). */
static int
memcntl(const void *addr, size_t len, int cmd, long arg)
{
    return (int)svr4_call6(SYS_sol_memcntl, addr, len, cmd, arg, 0, 0);
}
#endif

/* Write the changed pages of a map to the file. */
int
msync(void *addr, size_t len, int flags)
{
#if SVR4_IRIX
    /* IRIX: MS_ASYNC 1, MS_SYNC 0, MS_INVALIDATE 2. */
    long k = flags & MS_ASYNC ? 1 : 0;
    if (flags & MS_INVALIDATE)
        k |= 2;
    return (int)svr4_call3(SYS_irix_msync, addr, len, k);
#else
    /* The Solaris flags are the same as picolibc's. */
    return memcntl(addr, len, MC_SYNC, flags);
#endif
}

/* Lock pages in memory. */
#if SVR4_SOLARIS
int
mlock(const void *addr, size_t len)
{
    return memcntl(addr, len, MC_LOCK, 0);
}

/* Unlock pages. */
int
munlock(const void *addr, size_t len)
{
    return memcntl(addr, len, MC_UNLOCK, 0);
}

/* Lock all the pages of the process. */
int
mlockall(int flags)
{
    return memcntl(0, 0, MC_LOCKAS, flags);
}

/* Unlock all the pages of the process. */
int
munlockall(void)
{
    return memcntl(0, 0, MC_UNLOCKAS, 0);
}
#else
/* IRIX locks pages with other calls (mpin and plock), which this library
 * does not use. */
int
mlock(const void *addr, size_t len)
{
    (void)addr;
    (void)len;
    errno = ENOSYS;
    return -1;
}

/* Unlock pages. */
int
munlock(const void *addr, size_t len)
{
    (void)addr;
    (void)len;
    errno = ENOSYS;
    return -1;
}

/* Lock all the pages of the process. */
int
mlockall(int flags)
{
    (void)flags;
    errno = ENOSYS;
    return -1;
}

/* Unlock all the pages of the process. */
int
munlockall(void)
{
    errno = ENOSYS;
    return -1;
}
#endif

/* The first words of a thread stack that came from malloc. */
#define STACK_MAGIC 0x5354414bUL

/* Get memory for a thread stack. */
void *
__unix_stack_alloc(size_t size)
{
    void          *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    unsigned long *m;
    if (p != MAP_FAILED)
        return p;
    /* Some emulators cannot map memory: use the heap. The first two
     * words of the stack (its lowest addresses) mark it. */
    m = malloc(size);
    if (!m)
        return NULL;
    m[0] = STACK_MAGIC;
    m[1] = (unsigned long)(uintptr_t)m;
    return m;
}

/* Free a thread stack. */
void
__unix_stack_free(void *stack, size_t size)
{
    unsigned long *m = stack;
    if (m[0] == STACK_MAGIC && m[1] == (unsigned long)(uintptr_t)m)
        free(m);
    else
        munmap(stack, size);
}
