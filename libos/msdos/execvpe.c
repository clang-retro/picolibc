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

#define _GNU_SOURCE
#include "local-msdos.h"
#include <process.h>
#include <stdarg.h>
#include <stdlib.h>
#include <unistd.h>

/* Run program FILE, from the current directory or the PATH (with ";"
 * between its directories), and exit with its exit code. */
int
execvpe(const char *file, char * const argv[], char * const envp[])
{
    return spawnvpe(P_OVERLAY, file, argv, envp);
}

/* As execvpe, with the arguments after ARG0 up to a NULL, and the
 * environment after the NULL. */
int
execlpe(const char *file, const char *arg0, ...)
{
    va_list ap;
    size_t  n = 1;
    va_start(ap, arg0);
    while (va_arg(ap, char *))
        n++;
    char * const *envp = va_arg(ap, char * const *);
    va_end(ap);
    char **argv = malloc((n + 1) * sizeof(char *));
    if (!argv) {
        errno = ENOMEM;
        return -1;
    }
    argv[0] = (char *)arg0;
    va_start(ap, arg0);
    for (size_t i = 1; i <= n; i++)
        argv[i] = va_arg(ap, char *);
    va_end(ap);
    int r = spawnvpe(P_OVERLAY, file, argv, envp);
    free(argv);
    return r;
}

/* As execve, with the arguments after ARG0 up to a NULL, and the
 * environment after the NULL. */
int
execle(const char *path, const char *arg0, ...)
{
    va_list ap;
    size_t  n = 1;
    va_start(ap, arg0);
    while (va_arg(ap, char *))
        n++;
    char * const *envp = va_arg(ap, char * const *);
    va_end(ap);
    char **argv = malloc((n + 1) * sizeof(char *));
    if (!argv) {
        errno = ENOMEM;
        return -1;
    }
    argv[0] = (char *)arg0;
    va_start(ap, arg0);
    for (size_t i = 1; i <= n; i++)
        argv[i] = va_arg(ap, char *);
    va_end(ap);
    int r = spawnve(P_OVERLAY, path, argv, envp);
    free(argv);
    return r;
}
