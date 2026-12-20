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

#ifndef _VARARGS_H_
#define _VARARGS_H_

/*
 * The old (pre-ANSI) interface to variable arguments. A function with
 * variable arguments has the form:
 *
 *     int f(va_alist) va_dcl { va_list ap; va_start(ap); ... va_end(ap); }
 *
 * In C23 and C++ a function can have no named parameters: va_alist
 * becomes "..." and va_start takes one argument. Named parameters before
 * va_alist are then not possible.
 *
 * Before C23, on the CPUs that put all arguments on the stack in order
 * (i386, i8086, m68k), va_alist is a named int parameter, as in the old
 * UNIX compilers, and the arguments start at its address. Named
 * parameters before va_alist are then possible:
 *
 *     int f(fmt, va_alist) char *fmt; va_dcl { ... }
 *
 * Call such a function from another source file: in the file with the
 * definition, clang gives the call only the named parameters.
 *
 * Use <stdarg.h> for new code.
 */

#include <stdarg.h>

#undef va_start
#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L) || defined(__cplusplus)
#define va_alist     ...
#define va_dcl
#define va_start(ap) __builtin_c23_va_start(ap)
#elif defined(__i386__) || defined(__I86__) || defined(__m68k__)
#define va_alist     __va_alist
#define va_dcl       int __va_alist;
#define va_start(ap) ((ap) = (va_list)(void *)&__va_alist)
#else
#error "<varargs.h> needs C23 or C++ on this CPU: use <stdarg.h>"
#endif

#endif /* _VARARGS_H_ */
