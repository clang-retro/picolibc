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
#include <stdlib.h>

extern char                                   **environ;
extern int                                      main(int, char **, char **);
void                                            __main(void);

void __attribute__((__stdcall__, __noreturn__)) __xbox_start(void *context);

static char                                    *empty_env[1];
static char                                     program_name[] = "default.xbe";
static char                                    *default_argv[2] = { program_name, NULL };

/* Run the program on the main thread: make the drive letters, run the
 * constructors and main, then exit with its status. */
static void __attribute__((__stdcall__, __force_align_arg_pointer__))
main_thread(void *context)
{
    (void)context;
    environ = empty_env;
    __xbox_init_drives();
    __main();
    exit(main(1, default_argv, environ));
}

/* Call the start routine of a thread and end the thread when it
 * returns. The kernel calls this routine for each thread that
 * PsCreateSystemThreadEx makes. */
void __attribute__((__stdcall__, __force_align_arg_pointer__))
__xbox_thread_entry(__xbox_start_routine start, void *context)
{
    start(context);
    PsTerminateSystemThread(0);
}

/*
 * The entry point of the XBE. The kernel calls it on a thread with a
 * small stack, so it starts the main thread with the stack size of the
 * XBE header (the -Wl,--stack value of the link), and ends.
 */
void __attribute__((__stdcall__, __noreturn__, __force_align_arg_pointer__, __used__))
__xbox_start(void *context)
{
    (void)context;
    __xbox_handle thread;
    size_t        stack = __XBOX_IMAGE_STACK_SIZE;
    if (stack < 65536)
        stack = 65536;
    if (__XBOX_SUCCESS(PsCreateSystemThreadEx(&thread, 0, stack, 0, NULL, main_thread, NULL, 0, 0,
                                              __xbox_thread_entry))) {
        NtClose(thread);
        PsTerminateSystemThread(0);
    }
    /* No main thread: run main on this one. */
    main_thread(NULL);
    for (;;)
        ;
}
