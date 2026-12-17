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

#include "../../crt0.h"

/*
 * IA-64 has only the Linux variant of crt0: _start (crt0.S) passes the
 * address of argc. The other variants that picocrt builds start the
 * program with no arguments.
 */

void _cstart(void *orig_sp);

#ifdef CRT0_LINUX
char **environ;
char **__argv;

/* The parts of the ELF file header and program header that _cstart reads. */
struct ia64_ehdr {
    unsigned char  e_ident[16];
    unsigned short e_type, e_machine;
    unsigned int   e_version;
    unsigned long  e_entry, e_phoff, e_shoff;
    unsigned int   e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum;
};

struct ia64_phdr {
    unsigned int  p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};

#define IA64_PT_TLS 7
/* The thread control block (TCB) before the TLS block (TLS variant 1). */
#define IA64_TCB_SIZE 16

/* The linkers define __ehdr_start at the ELF header of the program. */
extern const struct ia64_ehdr __ehdr_start __attribute__((weak, visibility("hidden")));

/** Find the PT_TLS program header of the program, or return null. */
static const struct ia64_phdr *
ia64_find_tls(void)
{
    const struct ia64_ehdr *eh = &__ehdr_start;
    const char             *ph;
    unsigned                i;

    if (!eh)
        return 0;
    ph = (const char *)eh + eh->e_phoff;
    for (i = 0; i < eh->e_phnum; i++, ph += eh->e_phentsize)
        if (((const struct ia64_phdr *)ph)->p_type == IA64_PT_TLS)
            return (const struct ia64_phdr *)ph;
    return 0;
}

/*
 * Find argc, argv and the environment. Make the TLS block of the program
 * on the stack: the frame of _cstart stays until the program exits. Set
 * the thread pointer (r13) and start the program.
 */
void
_cstart(void *orig_sp)
{
    long                    argc = *(long *)orig_sp;
    char                  **argv = ((char **)orig_sp) + 1;
    const struct ia64_phdr *tls = ia64_find_tls();

    __argv = argv;
    environ = argv + argc + 1;
    if (tls) {
        unsigned long align = tls->p_align > IA64_TCB_SIZE ? tls->p_align : IA64_TCB_SIZE;
        /* The TLS block starts at tp + IA64_TCB_SIZE, rounded up to align. */
        unsigned long off = (IA64_TCB_SIZE + align - 1) & ~(align - 1);
        char         *mem = __builtin_alloca(align + off + tls->p_memsz);
        char         *tp = (char *)(((unsigned long)mem + align - 1) & ~(align - 1));

        memcpy(tp + off, (const void *)tls->p_vaddr, tls->p_filesz);
        memset(tp + off + tls->p_filesz, 0, tls->p_memsz - tls->p_filesz);
        __asm__ volatile("mov r13 = %0" : : "r"(tp) : "memory");
    }
    __start((int)argc, argv);
}
#else
/** Start the program with no arguments. */
void
_cstart(void *orig_sp)
{
    (void)orig_sp;
    __start();
}
#endif
