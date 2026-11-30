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

#ifndef _SYS_FCNTL_H_
#define _SYS_FCNTL_H_

#include <sys/_default_fcntl.h>

#ifdef _WIN32

/* Text and binary modes of the Windows C library. A file opened with
 * neither gets the mode in _fmode, which starts as O_TEXT. */
#define _FTEXT       0x10000
#define _FBINARY     0x20000
#define O_TEXT       _FTEXT
#define O_BINARY     _FBINARY
#define _O_TEXT      O_TEXT
#define _O_BINARY    O_BINARY
#define O_NOINHERIT  _FNOINHERIT
#define _O_NOINHERIT O_NOINHERIT
#define _O_RDONLY    O_RDONLY
#define _O_WRONLY    O_WRONLY
#define _O_RDWR      O_RDWR
#define _O_APPEND    O_APPEND
#define _O_CREAT     O_CREAT
#define _O_TRUNC     O_TRUNC
#define _O_EXCL      O_EXCL

_BEGIN_STD_C

extern int _fmode;

/* Set a descriptor to O_TEXT or O_BINARY. Returns the previous mode, or -1. */
int        setmode(int fd, int mode);
int        _setmode(int fd, int mode);

_END_STD_C

#elif defined(__MSDOS__)

/* 32-bit DOS: the text and binary modes of 16-bit DOS (see
 * libc/machine/i8086/sys/fcntl.h). A file opened with neither gets the
 * mode in _fmode, which starts as O_TEXT. */
#define _FTEXT    0x0004
#define _FBINARY  0x0010
#define O_TEXT    _FTEXT
#define O_BINARY  _FBINARY
#define _O_TEXT   O_TEXT
#define _O_BINARY O_BINARY

_BEGIN_STD_C

extern int _fmode;

/* Set a handle to O_TEXT or O_BINARY. Returns the previous mode, or -1. */
int        setmode(int fd, int mode);
int        _setmode(int fd, int mode);

_END_STD_C

#endif /* _WIN32, __MSDOS__ */

#endif /* _SYS_FCNTL_H_ */
