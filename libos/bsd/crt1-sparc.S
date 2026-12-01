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
 * Program entry for static BSD programs on 32-bit SPARC. The kernel starts
 * _start with sp pointing at a 64-byte register window save area, and
 * argc above it, then argv[], a null, envp[] and a null. OpenBSD's linker
 * command line names the entry __start, which is the same place.
 *
 * Built with -DRCRT0 for OpenBSD, this is rcrt0.o, the start of a static
 * position-independent program (clang's default on OpenBSD, which
 * OpenBSD/sparc 5.7 to 5.9 can run). The kernel loads such a program at a
 * random address, so first it applies its own relocations: each
 * R_SPARC_RELATIVE one puts the load address plus the addend in a word.
 * Until then nothing that needs a relocated word can run, so this is done
 * here, in assembly.
 */

	.text
	.p2align 2
	.globl	_start
	.type	_start, #function
#ifdef __OpenBSD__
	.globl	__start
	.type	__start, #function
__start:
#endif
_start:
	mov	0, %fp
#ifdef RCRT0
	/* o7 is the address of the call. Each %pc22 and %pc10 value is
	 * relative to its own instruction, 8 and 12 bytes after the call. */
1:	call	2f
	 nop
2:	sethi	%pc22(__ehdr_start + 8), %l0
	or	%l0, %pc10(__ehdr_start + 12), %l0
	add	%l0, %o7, %l0			! load address
	sethi	%pc22(_DYNAMIC + 20), %l1
	or	%l1, %pc10(_DYNAMIC + 24), %l1
	add	%l1, %o7, %l1
	mov	0, %l2				! DT_RELA
	mov	0, %l3				! DT_RELASZ
3:	ld	[%l1], %l4
	cmp	%l4, 0				! DT_NULL
	be	6f
	 cmp	%l4, 7				! DT_RELA
	bne,a	4f
	 nop
	ld	[%l1 + 4], %l2
4:	cmp	%l4, 8				! DT_RELASZ
	bne,a	5f
	 nop
	ld	[%l1 + 4], %l3
5:	ba	3b
	 add	%l1, 8, %l1
6:	cmp	%l2, 0
	be	9f
	 add	%l2, %l0, %l2			! first relocation
	add	%l3, %l2, %l3			! end of the relocations
7:	cmp	%l2, %l3
	bgeu	9f
	 nop
	ldub	[%l2 + 7], %l4			! the type: low byte of r_info
	cmp	%l4, 22				! R_SPARC_RELATIVE
	bne	8f
	 nop
	ld	[%l2], %l5			! offset
	ld	[%l2 + 8], %l6			! addend
	add	%l6, %l0, %l6
	st	%l6, [%l5 + %l0]
8:	ba	7b
	 add	%l2, 12, %l2
9:
#endif
	add	%sp, 64, %o0			! argc
	andn	%sp, 7, %sp
	call	__bsd_start
	 sub	%sp, 24, %sp			! the minimal stack frame of 96 bytes
	unimp	0
	.size	_start, . - _start

#include "bsd-asm-notes.h"

	.section .note.GNU-stack,"",@progbits
