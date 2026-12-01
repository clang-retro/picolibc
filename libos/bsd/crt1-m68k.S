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
 * Program entry for static BSD programs on m68k. The kernel starts _start
 * with sp pointing at argc, then argv[], a null, envp[] and a null.
 * OpenBSD's linker command line names the entry __start, which is the
 * same place.
 *
 * OpenBSD/m68k (to 5.6) cannot run a static position-independent
 * program, which clang makes by default on OpenBSD. Built with -DRCRT0,
 * this is rcrt0.o, which clang links for such a program: it refers to a
 * symbol that is not there, so that the link stops and its message says
 * to link with -no-pie.
 */

	.text
	.p2align 2
	.globl	_start
	.type	_start, @function
#ifdef __OpenBSD__
	.globl	__start
	.type	__start, @function
__start:
#endif
_start:
	suba.l	%a6, %a6
	move.l	%sp, -(%sp)
	bsr.l	__bsd_start
	illegal
	.size	_start, . - _start

#ifdef RCRT0
	.section .rodata
	.long	__static_pie_is_not_supported_on_this_cpu__link_with_no_pie
#endif

#include "bsd-asm-notes.h"

	.section .note.GNU-stack,"",@progbits
