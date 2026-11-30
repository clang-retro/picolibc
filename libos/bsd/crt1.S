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
 * Program entry for static BSD programs on x86. The kernel starts _start
 * with esp pointing at argc, then argv[], a null, envp[] and a null.
 * OpenBSD's linker command line names the entry __start, which is the
 * same place.
 *
 * Built with -DRCRT0 for OpenBSD, this is rcrt0.o, the start of a static
 * position-independent program (clang's default on OpenBSD, which OpenBSD
 * 5.3 and later can run). The kernel loads such a program at a random
 * address, so first it applies its own relocations: each R_386_RELATIVE
 * one adds the load address to a word. Until then nothing that needs a
 * relocated word can run, so this is done here, in assembly.
 */

	.text
	.align	4
	.globl	_start
	.type	_start, @function
#ifdef __OpenBSD__
	.globl	__start
	.type	__start, @function
__start:
#endif
_start:
	xorl	%ebp, %ebp
#ifdef RCRT0
	call	1f
1:	popl	%ebx
	addl	$_GLOBAL_OFFSET_TABLE_+(.-1b), %ebx
	leal	__ehdr_start@GOTOFF(%ebx), %edx	/* load address */
	leal	_DYNAMIC@GOTOFF(%ebx), %esi
	xorl	%ecx, %ecx			/* DT_REL */
	xorl	%edi, %edi			/* DT_RELSZ */
2:	movl	(%esi), %eax
	testl	%eax, %eax			/* DT_NULL */
	jz	4f
	cmpl	$17, %eax			/* DT_REL */
	jne	3f
	movl	4(%esi), %ecx
3:	cmpl	$18, %eax			/* DT_RELSZ */
	jne	5f
	movl	4(%esi), %edi
5:	addl	$8, %esi
	jmp	2b
4:	testl	%ecx, %ecx
	jz	8f
	addl	%edx, %ecx			/* first relocation */
	addl	%ecx, %edi			/* end of the relocations */
6:	cmpl	%edi, %ecx
	jae	8f
	cmpb	$8, 4(%ecx)			/* R_386_RELATIVE */
	jne	7f
	movl	(%ecx), %eax
	addl	%edx, (%edx,%eax)
7:	addl	$8, %ecx
	jmp	6b
8:
#endif
	movl	%esp, %eax
	andl	$-16, %esp
	subl	$12, %esp
	pushl	%eax
	call	__bsd_start
	hlt
	.size	_start, . - _start

#ifdef __NetBSD__
/*
 * NetBSD's kernel runs an ELF program as a NetBSD one only with this note
 * (NT_NETBSD_IDENT, with the release it was built for: 1.5, the first
 * ELF release on x86).
 */
	.section .note.netbsd.ident, "a", @note
	.p2align 2
	.long	7
	.long	4
	.long	1
	.asciz	"NetBSD"
	.p2align 2
	.long	105000000
#endif

#ifdef __OpenBSD__
/*
 * The OpenBSD ident note. OpenBSD's kernel runs an ELF program as an
 * OpenBSD one with this note or the OpenBSD OS/ABI byte in the ELF
 * header, which lld also writes; the oldest ELF releases look only for
 * the note.
 */
	.section .note.openbsd.ident, "a", @note
	.p2align 2
	.long	8
	.long	4
	.long	1
	.asciz	"OpenBSD"
	.long	0
#endif

	.section .note.GNU-stack,"",@progbits
