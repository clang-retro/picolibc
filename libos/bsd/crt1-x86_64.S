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
 * Program entry for static BSD programs on x86-64. The kernel puts argc,
 * then argv[], a null, envp[] and a null, each 8 bytes, on the stack.
 * NetBSD and OpenBSD start _start with rsp pointing at argc. FreeBSD
 * gives the address of argc in rdi, and rsp can be 8 bytes below it
 * (FreeBSD aligns rsp + 8 to 16 bytes). OpenBSD's linker command line
 * names the entry __start, which is the same place.
 *
 * Built with -DRCRT0 for OpenBSD, this is rcrt0.o, the start of a static
 * position-independent program (clang's default on OpenBSD, which OpenBSD
 * 5.7 and later can run). The kernel loads such a program at a random
 * address, so first it applies its own relocations: each
 * R_X86_64_RELATIVE one puts the load address plus the addend in a word.
 * Until then nothing that needs a relocated word can run, so this is done
 * here, in assembly.
 */

	.text
	.p2align 4
	.globl	_start
	.type	_start, @function
#ifdef __OpenBSD__
	.globl	__start
	.type	__start, @function
__start:
#endif
_start:
	endbr64					/* for IBT (OpenBSD 7.4 and later) */
	xorl	%ebp, %ebp
#ifdef RCRT0
	leaq	__ehdr_start(%rip), %rdx	/* load address */
	leaq	_DYNAMIC(%rip), %rsi
	xorl	%ecx, %ecx			/* DT_RELA */
	xorl	%edi, %edi			/* DT_RELASZ */
2:	movq	(%rsi), %rax
	testq	%rax, %rax			/* DT_NULL */
	jz	4f
	cmpq	$7, %rax			/* DT_RELA */
	jne	3f
	movq	8(%rsi), %rcx
3:	cmpq	$8, %rax			/* DT_RELASZ */
	jne	5f
	movq	8(%rsi), %rdi
5:	addq	$16, %rsi
	jmp	2b
4:	testq	%rcx, %rcx
	jz	8f
	addq	%rdx, %rcx			/* first relocation */
	addq	%rcx, %rdi			/* end of the relocations */
6:	cmpq	%rdi, %rcx
	jae	8f
	cmpl	$8, 8(%rcx)			/* R_X86_64_RELATIVE */
	jne	7f
	movq	(%rcx), %rax			/* offset */
	movq	16(%rcx), %r8			/* addend */
	addq	%rdx, %r8
	movq	%r8, (%rdx,%rax)
7:	addq	$24, %rcx
	jmp	6b
8:
#endif
#ifndef __FreeBSD__
	movq	%rsp, %rdi
#endif
	andq	$-16, %rsp
	call	__bsd_start
	hlt
	.size	_start, . - _start

#include "bsd-asm-notes.h"

	.section .note.GNU-stack,"",@progbits
