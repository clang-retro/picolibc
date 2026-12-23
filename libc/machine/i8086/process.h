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

/* <process.h> of the DOS compilers: start programs and end the program. */

#ifndef _PROCESS_H_
#define _PROCESS_H_

#include <sys/cdefs.h>
#include <stdlib.h>
#include <unistd.h>

_BEGIN_STD_C

/*
 * Start programs. P_WAIT runs the program and returns its exit code, and
 * P_OVERLAY runs it and then exits with its exit code (as exec does).
 * P_NOWAIT starts it as a child process and returns its process ID (for
 * waitpid); this needs the process kernel of dos-sdk, else it gives
 * EINVAL. A name
 * without an extension gets .COM and then .EXE. The p forms look in the
 * current directory and then in the PATH. The e forms give the program
 * the environment __envp, the others environ.
 */
#define P_WAIT     0
#define P_NOWAIT   1
#define P_OVERLAY  2
#define _P_WAIT    P_WAIT
#define _P_NOWAIT  P_NOWAIT
#define _P_OVERLAY P_OVERLAY

int  spawnl(int __mode, const char *__path, const char *__arg0, ...);
int  spawnle(int __mode, const char *__path, const char *__arg0, ...);
int  spawnlp(int __mode, const char *__file, const char *__arg0, ...);
int  spawnlpe(int __mode, const char *__file, const char *__arg0, ...);
int  spawnv(int __mode, const char *__path, char  *const __argv[]);
int  spawnve(int __mode, const char *__path, char  *const __argv[], char  *const __envp[]);
int  spawnvp(int __mode, const char *__file, char  *const __argv[]);
int  spawnvpe(int __mode, const char *__file, char  *const __argv[], char  *const __envp[]);

/* execlpe and execvpe, which <unistd.h> declares only for some feature
 * macros. */
int  execlpe(const char *__file, const char *, ...);
int  execvpe(const char *__file, char  *const __argv[], char  *const __envp[]);

/* Do the work of exit (atexit functions, destructors, flush the
 * streams), but return to the caller. */
void _cexit(void);
/* Return to the caller. As in Microsoft C, this does no atexit
 * functions and does not flush the streams. */
void _c_exit(void);

_END_STD_C

#endif /* _PROCESS_H_ */
