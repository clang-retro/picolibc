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
 * long f) on m68k: trap #0 with the number in d0 and the arguments on the
 * stack above a return address, as the BSD kernels find them for a libc
 * stub. The result comes back in d0, with the low word of a 64-bit result
 * in d1, which is where a function returns a long long: __bsd_syscall64 is
 * the same code. On failure the kernel sets the carry flag and puts the
 * error in d0.
 */

/*
 * __bsd_syscall8 is the same code with eight argument words (a to h), for
 * the calls that have a 64-bit argument and more than six words on a
 * 32-bit CPU (mmap) or seven arguments on x86-64.
 */

	.text
	.p2align 2
	.globl	__bsd_syscall
	.type	__bsd_syscall, @function
	.globl	__bsd_syscall64
	.type	__bsd_syscall64, @function
	.globl	__bsd_syscall8
	.type	__bsd_syscall8, @function
__bsd_syscall:
__bsd_syscall64:
__bsd_syscall8:
	move.l	(4,%sp), %d0
	/* Copy the eight argument words below the return address, and put
	 * a word for a return address below them. */
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	move.l	(36,%sp), -(%sp)
	clr.l	-(%sp)
.Lbsd_trap:
	trap	#0
	bcs	.Lerror
	lea	(36,%sp), %sp
	rts
.Lerror:
	lea	(36,%sp), %sp
	move.l	%d0, (4,%sp)
	bra	__bsd_error
	.size	__bsd_syscall, . - __bsd_syscall
	.size	__bsd_syscall64, . - __bsd_syscall64
	.size	__bsd_syscall8, . - __bsd_syscall8

#include "bsd-asm-pinsyscalls.h"

	.section .note.GNU-stack,"",@progbits
