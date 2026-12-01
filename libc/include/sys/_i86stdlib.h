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

/* The <stdlib.h> functions of DOS compilers (Microsoft C and Borland C):
   number conversions, file name paths, bit rotations, exit functions,
   max and min, and randomize. */

#ifndef _SYS__I86STDLIB_H_
#define _SYS__I86STDLIB_H_

#include <sys/cdefs.h>
#include <sys/_types.h>
#define __need_size_t
#include <stddef.h>

_BEGIN_STD_C

#if __MISC_VISIBLE

/* The digits of a double, for printf-like output: ecvt gives __ndigit
   digits, fcvt __ndigit digits after the point, gcvt a string in %g
   form. */
char *ecvt(double, int, int *, int *) __picolibc_export;
char *fcvt(double, int, int *, int *) __picolibc_export;
char *gcvt(double, int, char *) __picolibc_export;

/* A long, or an unsigned long, as digits of base __radix (2 to 36). */
char *ltoa(long, char *, int) __picolibc_export;
char *ultoa(unsigned long, char *, int) __picolibc_export;

/* The maximum lengths of the parts of a path, for _makepath and
   _splitpath. */
#define _MAX_PATH  260
#define _MAX_DRIVE 3
#define _MAX_DIR   256
#define _MAX_FNAME 256
#define _MAX_EXT   256

/* The full path of __path in __buf of __size bytes (a new block from
   malloc when __buf is NULL). Return the path, or NULL. */
char *_fullpath(char *__buf, const char *__path, size_t __size) __picolibc_export;
/* Make a path from a drive, a directory, a name and an extension. */
void  _makepath(char *__path, const char *__drive, const char *__dir, const char *__fname,
                const char *__ext) __picolibc_export;
/* Split a path into its drive, directory, name and extension. Each
   output can be NULL. */
void  _splitpath(const char *__path, char *__drive, char *__dir, char *__fname, char *__ext)
    __picolibc_export;
/* Find the file __name in the current directory, then in the directories
   of the environment variable __var. Put its full path in __buf, or an
   empty string. */
void          _searchenv(const char *__name, const char *__var, char *__buf) __picolibc_export;

/* Rotate the bits of a value left or right by __shift. */
unsigned long _lrotl(unsigned long, int) __picolibc_export;
unsigned long _lrotr(unsigned long, int) __picolibc_export;
unsigned int  _rotl(unsigned int, int) __picolibc_export;
unsigned int  _rotr(unsigned int, int) __picolibc_export;

/* Copy __n bytes from __from to __to, with the two bytes of each pair
   swapped. */
void swab(const void * __restrict __from, void * __restrict __to, __ssize_t __n) __picolibc_export;

/* A function for exit to call, as atexit. Return it, or NULL. */
typedef int (*onexit_t)(void);
onexit_t    onexit(onexit_t) __picolibc_export;

/* Start rand with a seed from the clock. */
void        randomize(void) __picolibc_export;

#if !defined(__cplusplus) && !defined(_LIBC)
#ifndef max
#define max(__a, __b) (((__a) > (__b)) ? (__a) : (__b))
#endif
#ifndef min
#define min(__a, __b) (((__a) < (__b)) ? (__a) : (__b))
#endif
#endif

#endif /* __MISC_VISIBLE */

_END_STD_C

#endif /* _SYS__I86STDLIB_H_ */
