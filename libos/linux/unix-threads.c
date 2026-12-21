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
 * The parts of the user-mode threads of the UNIX layers (libos/unix)
 * that the Linux layer supplies: the sleep of the process, the stacks of
 * the threads and their TLS blocks.
 */

#define _GNU_SOURCE
#include "../unix/local-unix.h"
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

int __linux_nanosleep(const struct timespec *request, struct timespec *remain);

/* Suspend the process (all of its threads) for the time in req. */
int
__unix_nanosleep(const struct timespec *req, struct timespec *rem)
{
    return __linux_nanosleep(req, rem);
}

/* Get memory for the stack of a thread. */
void *
__unix_stack_alloc(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}

/* Give back the stack of a thread. */
void
__unix_stack_free(void *stack, size_t size)
{
    munmap(stack, size);
}

/* The parts of the ELF file header and program header that are read. */
struct tls_ehdr {
    unsigned char  e_ident[16];
    unsigned short e_type, e_machine;
    unsigned int   e_version;
    unsigned long  e_entry, e_phoff, e_shoff;
    unsigned int   e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum;
};

struct tls_phdr {
    unsigned int  p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};

#define TLS_PT_TLS   7
/* The thread control block before the TLS block (TLS variant 1). */
#define TLS_TCB_SIZE 16

/* The linkers define __ehdr_start at the ELF header of the program. */
extern const struct tls_ehdr __ehdr_start __attribute__((weak, visibility("hidden")));

/* Find the PT_TLS program header of the program, or return NULL. */
static const struct tls_phdr *
tls_segment(void)
{
    const struct tls_ehdr *eh = &__ehdr_start;
    const char            *ph;
    unsigned               i;

    if (!eh)
        return NULL;
    ph = (const char *)eh + eh->e_phoff;
    for (i = 0; i < eh->e_phnum; i++, ph += eh->e_phentsize)
        if (((const struct tls_phdr *)ph)->p_type == TLS_PT_TLS)
            return (const struct tls_phdr *)ph;
    return NULL;
}

/* The size of the TLS segment of the program, or 0. */
size_t
__unix_tls_size(void)
{
    const struct tls_phdr *tls = tls_segment();
    return tls ? tls->p_memsz : 0;
}

/*
 * Make a TLS block for a new thread, with the same layout that the start
 * code (picocrt) makes for the main thread: the thread pointer points to
 * a TCB of 16 bytes, and the TLS block follows at the alignment of the
 * segment.
 */
void *
__unix_tls_new(void **mem)
{
    const struct tls_phdr *tls = tls_segment();
    unsigned long          align, off;
    char                  *tp;

    *mem = NULL;
    if (!tls)
        return NULL;
    align = tls->p_align > TLS_TCB_SIZE ? tls->p_align : TLS_TCB_SIZE;
    off = (TLS_TCB_SIZE + align - 1) & ~(align - 1);
    *mem = malloc(align + off + tls->p_memsz);
    if (!*mem)
        return NULL;
    tp = (char *)(((unsigned long)*mem + align - 1) & ~(align - 1));
    memset(tp, 0, off);
    memcpy(tp + off, (const void *)tls->p_vaddr, tls->p_filesz);
    memset(tp + off + tls->p_filesz, 0, tls->p_memsz - tls->p_filesz);
    return tp;
}
