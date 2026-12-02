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
 * long f) on 32-bit MIPS (o32): the syscall instruction, with the number
 * in v0, the first four arguments in a0 to a3 and the others on the
 * stack at sp + 16, as for a function. The result comes back in v0, with
 * the second word of a 64-bit result in v1, which is where a function
 * returns a long long: __bsd_syscall64 is the same code. On failure the
 * kernel sets a3 to a nonzero value and puts the error in v0.
 *
 * The library is not position-independent code (clang's default for
 * NetBSD/mips), so gp is not used.
 */

/*
 * __bsd_syscall8 is the same code with eight argument words (a to h), for
 * the calls that have a 64-bit argument and more than six words on a
 * 32-bit CPU (mmap) or seven arguments on x86-64.
 */

	.text
	.p2align 2
	.set	noreorder
	.globl	__bsd_syscall
	.type	__bsd_syscall, @function
	.globl	__bsd_syscall64
	.type	__bsd_syscall64, @function
	.globl	__bsd_syscall8
	.type	__bsd_syscall8, @function
	.ent	__bsd_syscall
__bsd_syscall:
__bsd_syscall64:
__bsd_syscall8:
	move	$v0, $a0
	move	$a0, $a1
	move	$a1, $a2
	move	$a2, $a3
	lw	$a3, 16($sp)
	lw	$t0, 20($sp)
	lw	$t1, 24($sp)
	lw	$t2, 28($sp)
	lw	$t3, 32($sp)
	addiu	$sp, $sp, -32
	sw	$t0, 16($sp)
	sw	$t1, 20($sp)
	sw	$t2, 24($sp)
	sw	$t3, 28($sp)
.Lbsd_trap:
	syscall
	bnez	$a3, 1f
	 addiu	$sp, $sp, 32
	jr	$ra
	 nop
1:	j	__bsd_error
	 move	$a0, $v0
	.end	__bsd_syscall
	.size	__bsd_syscall, . - __bsd_syscall
	.size	__bsd_syscall64, . - __bsd_syscall64
	.size	__bsd_syscall8, . - __bsd_syscall8
	.set	reorder

#include "bsd-asm-pinsyscalls.h"

	.section .note.GNU-stack,"",@progbits
