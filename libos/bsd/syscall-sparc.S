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
 * long __bsd_syscall(long n, long a, long b, long c, long d, long e,
 * long f) on 32-bit SPARC: ta 0 with the number in g1 and the arguments
 * in o0 to o5, on NetBSD and OpenBSD. The result comes back in o0, with
 * the low word of a 64-bit result in o1, which is where a function returns
 * a long long: __bsd_syscall64 is the same code. On failure the kernel sets
 * the carry flag and puts the error in o0. The seventh argument of a
 * function is on the stack at sp + 92.
 */

/*
 * __bsd_syscall8 is the same code with eight argument words (a to h), for
 * the calls that have a 64-bit argument and more than six words on a
 * 32-bit CPU (mmap) or seven arguments on x86-64.
 */

	.text
	.p2align 2
	.globl	__bsd_syscall
	.type	__bsd_syscall, #function
	.globl	__bsd_syscall64
	.type	__bsd_syscall64, #function
	.globl	__bsd_syscall8
	.type	__bsd_syscall8, #function
__bsd_syscall:
__bsd_syscall64:
__bsd_syscall8:
	mov	%o0, %g1
	mov	%o1, %o0
	mov	%o2, %o1
	mov	%o3, %o2
	mov	%o4, %o3
	mov	%o5, %o4
	ld	[%sp + 92], %o5
	/* The kernel finds the seventh and eighth words at sp + 92: move g
	 * and h down one word. g2 is free across calls. */
	ld	[%sp + 96], %g2
	st	%g2, [%sp + 92]
	ld	[%sp + 100], %g2
	st	%g2, [%sp + 96]
.Lbsd_trap:
	ta	0
	bcs	1f
	 nop
	retl
	 nop
	/* Call __bsd_error with the error, and keep o7, so that it returns to
	 * the caller of __bsd_syscall. */
1:	mov	%o7, %g1
	call	__bsd_error
	 mov	%g1, %o7
	.size	__bsd_syscall, . - __bsd_syscall
	.size	__bsd_syscall64, . - __bsd_syscall64
	.size	__bsd_syscall8, . - __bsd_syscall8

#include "bsd-asm-pinsyscalls.h"

	.section .note.GNU-stack,"",@progbits
