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

/* <direct.h> of Microsoft C: directories and drives. */

#ifndef _DIRECT_H_
#define _DIRECT_H_

#include <sys/cdefs.h>
#include <unistd.h>

_BEGIN_STD_C

/* Make directory __path. In the DOS compilers mkdir takes no mode. The
 * macro takes the call with one argument here and the POSIX call with
 * two arguments to the mkdir of <sys/stat.h>. */
int _mkdir(const char *__path);
#ifndef mkdir
#define __DOS_MKDIR(__a, __b, __f, ...) __f
#define mkdir(...)                      __DOS_MKDIR(__VA_ARGS__, mkdir, _mkdir, )(__VA_ARGS__)
#endif

/* The Microsoft C 7 names of chdir, getcwd and rmdir. */
#define _chdir  chdir
#define _getcwd getcwd
#define _rmdir  rmdir

/* Return the current drive: 1 is A:, 2 is B: and so on. */
int   _getdrive(void);
/* Make __drive (1 is A:) the current drive. Return 0, or -1 if the drive
 * does not exist. */
int   _chdrive(int __drive);
/* Put the current directory of __drive (1 is A:, 0 the current drive) in
 * __buf as "X:\PATH". With a null __buf, allocate at least __maxlen bytes
 * with malloc. Return the buffer, or NULL. */
char *_getdcwd(int __drive, char *__buf, int __maxlen);

_END_STD_C

#endif /* _DIRECT_H_ */
