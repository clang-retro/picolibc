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
 * long __nextstep_syscall(long n, long a, long b, long c, long d, long e,
 * long f): make a NeXTSTEP system call, as the stubs of NeXT's libsys do.
 *
 * 68k: the number in d0 and the arguments in d1 to d6, then "trap #4".
 * i386: the number in eax and the arguments on the stack above a return
 * address, then "lcall $0x2b,$0". Here the six arguments are copied below
 * a dummy return address.
 *
 * On failure the kernel sets the carry flag and puts the error number in
 * d0 or eax, which goes to __nextstep_error.
 */

#if defined(__m68k__)

	.text
	.align	1
	.globl	___nextstep_syscall
___nextstep_syscall:
	movem.l	%d2-%d6, -(%sp)
	move.l	(24,%sp), %d0
	move.l	(28,%sp), %d1
	move.l	(32,%sp), %d2
	move.l	(36,%sp), %d3
	move.l	(40,%sp), %d4
	move.l	(44,%sp), %d5
	move.l	(48,%sp), %d6
	trap	#4
	movem.l	(%sp)+, %d2-%d6
	bcs	1f
	rts
1:	move.l	%d0, (4,%sp)
	jmp	___nextstep_error

#elif defined(__i386__)

	.text
	.align	2
	.globl	___nextstep_syscall
___nextstep_syscall:
	movl	4(%esp), %eax
	pushl	28(%esp)
	pushl	28(%esp)
	pushl	28(%esp)
	pushl	28(%esp)
	pushl	28(%esp)
	pushl	28(%esp)
	pushl	$0
	lcall	$0x2b, $0
	jc	1f
	addl	$28, %esp
	ret
1:	addl	$28, %esp
	movl	%eax, 4(%esp)
	jmp	___nextstep_error

#else
#error "NeXTSTEP runs on the 68k and i386"
#endif
