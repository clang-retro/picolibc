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

/* system: the command processor (COMSPEC, else COMMAND.COM from the
 * PATH) with /C and the command. */

#include "local-msdos.h"
#include <process.h>
#include <stdlib.h>
#include <string.h>

/* Find the command processor. Put its file in BUF. Return 0 or -1. */
static int
find_shell(char *buf, size_t size)
{
    const char *shell = getenv("COMSPEC");
    if (shell && *shell && __msdos_find_program(buf, size, shell, 0) == 0)
        return 0;
    return __msdos_find_program(buf, size, "COMMAND.COM", 1);
}

/* Run COMMAND with the command processor. With a null COMMAND, return
 * nonzero when there is a command processor. Else return its exit code
 * as waitpid gives a status (the code times 256), or -1. */
int
system(const char *command)
{
    char path[128], tail[128];
    if (!command)
        return find_shell(path, sizeof(path)) == 0;
    size_t n = strlen(command);
    if (n + 4 > 126) {
        errno = E2BIG;
        return -1;
    }
    if (find_shell(path, sizeof(path)) < 0)
        return -1;
    tail[0] = (char)(n + 4);
    memcpy(tail + 1, " /C ", 4);
    memcpy(tail + 5, command, n);
    tail[5 + n] = '\r';
    int r = __msdos_exec(P_WAIT, path, tail, NULL);
    return r < 0 ? -1 : (r & 0xff) << 8;
}
