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
 * long f) on x86-64: the syscall instruction, with the number in rax and
 * the arguments in rdi, rsi, rdx, r10, r8 and r9, on all three BSDs. The
 * result comes back in rax. On failure the kernel sets the carry flag
 * and puts the error in rax. A 64-bit result fits in rax, so
 * __bsd_syscall64 is the same code.
 */

/*
 * __bsd_syscall8 is the same code with eight argument words (a to h), for
 * the calls that have a 64-bit argument and more than six words on a
 * 32-bit CPU (mmap) or seven arguments on x86-64.
 */

	.text
	.p2align 4
	.globl	__bsd_syscall
	.type	__bsd_syscall, @function
	.globl	__bsd_syscall64
	.type	__bsd_syscall64, @function
	.globl	__bsd_syscall8
	.type	__bsd_syscall8, @function
__bsd_syscall:
__bsd_syscall64:
__bsd_syscall8:
	endbr64					/* for IBT (OpenBSD 7.4 and later) */
	movq	%rdi, %rax
	movq	%rsi, %rdi
	movq	%rdx, %rsi
	movq	%rcx, %rdx
	movq	%r8, %r10
	movq	%r9, %r8
	movq	8(%rsp), %r9
	/* The kernel finds a seventh argument at rsp + 8: put g there, below
	 * a word for a return address. */
	pushq	16(%rsp)
	pushq	$0
.Lbsd_trap:
	syscall
	leaq	16(%rsp), %rsp
	jc	1f
	/* The second result (fork and pipe). */
	movq	%rdx, __bsd_rv1(%rip)
	ret
1:	movq	%rax, %rdi
	jmp	__bsd_error
	.size	__bsd_syscall, . - __bsd_syscall
	.size	__bsd_syscall64, . - __bsd_syscall64
	.size	__bsd_syscall8, . - __bsd_syscall8

#include "bsd-asm-pinsyscalls.h"

	.section .note.GNU-stack,"",@progbits
