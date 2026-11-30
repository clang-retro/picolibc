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

#include "local-nextstep.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;
extern int    main(int, char **, char **);
void          __nextstep_start(long *ap) __attribute__((noreturn, used));

/* The parts of the Mach-O header and segment command that this file
 * reads. The link editor defines _mh_execute_header at the start of the
 * __TEXT segment of every executable. */
struct nx_mach_header {
    uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags;
};
struct nx_load_command {
    uint32_t cmd, cmdsize;
};
struct nx_segment_command {
    uint32_t cmd, cmdsize;
    char     segname[16];
    uint32_t vmaddr, vmsize, fileoff, filesize, maxprot, initprot, nsects, flags;
};
struct nx_section {
    char     sectname[16];
    char     segname[16];
    uint32_t addr, size, offset, align, reloff, nreloc, flags, reserved1, reserved2;
};

#define NX_LC_SEGMENT 1

extern const struct nx_mach_header _mh_execute_header;

/*
 * Call the function pointers in the __TEXT section of the given name: the
 * static constructors (__constructor) in order, or the static destructors
 * (__destructor) in reverse order. These are the sections of NeXT's own
 * static programs; ld_classic does not accept __mod_init_func in a static
 * link. NeXTSTEP's kernel does not run them, and ld_classic defines no
 * symbols for the start and end of a section, so find them in the
 * program's own Mach-O header.
 */
static void
run_section_functions(const char *name, int reverse)
{
    const char *p = (const char *)(&_mh_execute_header + 1);
    for (uint32_t i = 0; i < _mh_execute_header.ncmds; i++) {
        const struct nx_load_command *lc = (const struct nx_load_command *)p;
        if (lc->cmd == NX_LC_SEGMENT) {
            const struct nx_segment_command *seg = (const struct nx_segment_command *)p;
            const struct nx_section         *sect = (const struct nx_section *)(seg + 1);
            for (uint32_t s = 0; s < seg->nsects; s++, sect++) {
                if (strncmp(sect->segname, "__TEXT", sizeof(sect->segname)) != 0
                    || strncmp(sect->sectname, name, sizeof(sect->sectname)) != 0)
                    continue;
                void     (**fn)(void) = (void (**)(void))(uintptr_t)sect->addr;
                uint32_t n = sect->size / sizeof(*fn);
                for (uint32_t k = 0; k < n; k++)
                    fn[reverse ? n - 1 - k : k]();
            }
        }
        p += lc->cmdsize;
    }
}

/* Run the static destructors; exit calls it. */
static void
run_destructors(void)
{
    run_section_functions("__destructor", 1);
}

/* ap points at argc, followed by argv[], a null, envp[] and a null. Make
 * argv and environ, run the static constructors and call main. */
void
__nextstep_start(long *ap)
{
    int    argc = (int)ap[0];
    char **argv = (char **)(ap + 1);
    environ = argv + argc + 1;
    atexit(run_destructors);
    run_section_functions("__constructor", 0);
    exit(main(argc, argv, environ));
}
