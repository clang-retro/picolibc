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
 * long f) on 32-bit PowerPC: sc with the number in r0 and the arguments
 * in r3 to r8, on all three BSDs. The result comes back in r3, with the
 * low word of a 64-bit result in r4, which is where a function returns a
 * long long: __bsd_syscall64 is the same code. On failure the kernel sets
 * the summary-overflow bit of cr0 and puts the error in r3.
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
	mr	0, 3
	mr	3, 4
	mr	4, 5
	mr	5, 6
	mr	6, 7
	mr	7, 8
	mr	8, 9
	mr	9, 10
	lwz	10, 8(1)
.Lbsd_trap:
	sc
	bnslr
	b	__bsd_error
	.size	__bsd_syscall, . - __bsd_syscall
	.size	__bsd_syscall64, . - __bsd_syscall64
	.size	__bsd_syscall8, . - __bsd_syscall8

#include "bsd-asm-pinsyscalls.h"

	.section .note.GNU-stack,"",@progbits
