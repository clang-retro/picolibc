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
 * C startup for OS-9 programs: argv from the parameter string, then main.
 * argv[0] is the name of the program module.
 */

#include "local-os9.h"
#include <stdlib.h>
#include <string.h>
#include <sys/_initfini.h>
#include <unistd.h>

extern char **environ;
extern int    main(int, char **, char **);
void          __os9_start(void) __attribute__((noreturn));

static char  *empty_env[1];

/*
 * Splits the n bytes at s into words at blanks, with "..." and '...'
 * quoting. Stores the words at out and pointers to them in argv, if argv is
 * not NULL. Returns the number of words.
 */
static int
split_params(char **argv, char *out, const char *s, unsigned long n)
{
    int           argc = 0;
    unsigned long i = 0;

    while (i < n) {
        while (i < n && (s[i] == ' ' || s[i] == '\t'))
            i++;
        if (i >= n)
            break;
        if (argv)
            argv[argc] = out;
        char quote = 0;
        while (i < n && (quote || (s[i] != ' ' && s[i] != '\t'))) {
            char c = s[i++];
            if (quote && c == quote)
                quote = 0;
            else if (!quote && (c == '"' || c == '\''))
                quote = c;
            else if (argv)
                *out++ = c;
        }
        if (argv)
            *out++ = '\0';
        argc++;
    }
    return argc;
}

/*
 * Makes argc and argv from the module name and the parameter string, runs
 * the constructors and main, and exits with the result of main.
 */
void
__os9_start(void)
{
    const char   *params = __os9_params;
    unsigned long len = __os9_param_size;

    /* The parameter string ends at the first carriage return or NUL. */
    for (unsigned long i = 0; i < len; i++)
        if (params[i] == '\r' || params[i] == '\n' || params[i] == '\0') {
            len = i;
            break;
        }

    /* M$Name: the offset of the module name from the module start. */
    const char *name = "";
    if (__os9_module) {
        uint32_t off;
        memcpy(&off, __os9_module + 0x0C, sizeof(off));
        name = __os9_module + off;
    }

    int    argc = 1 + split_params(NULL, NULL, params, len);
    char **argv = malloc((argc + 1) * sizeof(char *) + len + 1);
    if (!argv)
        _exit(1);
    split_params(argv + 1, (char *)(argv + argc + 1), params, len);
    argv[0] = (char *)name;
    argv[argc] = NULL;
    environ = empty_env;

    __libc_init_array();
    exit(main(argc, argv, environ));
}
