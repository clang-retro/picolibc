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
 * Program entry for static BSD programs on 32-bit PowerPC. The kernel
 * starts _start with argc in r3, argv in r4 and envp in r5, on all three
 * BSDs. OpenBSD's linker command line names the entry __start, which is
 * the same place.
 *
 * Built with -DRCRT0 for OpenBSD, this is rcrt0.o, the start of a static
 * position-independent program (clang's default on OpenBSD). The kernel
 * loads such a program at a random address, so first it applies its own
 * relocations: each R_PPC_RELATIVE one puts the load address plus the
 * addend in a word. Until then nothing that needs a relocated word can
 * run, so this is done here, in assembly. It keeps r3 to r5.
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
#ifdef RCRT0
	bcl	20, 31, 1f
1:	mflr	11
	addis	12, 11, (__ehdr_start - 1b)@ha
	addi	12, 12, (__ehdr_start - 1b)@l	/* load address */
	addis	10, 11, (_DYNAMIC - 1b)@ha
	addi	10, 10, (_DYNAMIC - 1b)@l
	li	6, 0				/* DT_RELA */
	li	7, 0				/* DT_RELASZ */
2:	lwz	0, 0(10)
	cmpwi	0, 0				/* DT_NULL */
	beq	4f
	cmpwi	0, 7				/* DT_RELA */
	bne	3f
	lwz	6, 4(10)
3:	cmpwi	0, 8				/* DT_RELASZ */
	bne	5f
	lwz	7, 4(10)
5:	addi	10, 10, 8
	b	2b
4:	cmpwi	6, 0
	beq	8f
	add	6, 6, 12			/* first relocation */
	add	7, 7, 6				/* end of the relocations */
6:	cmplw	6, 7
	bge	8f
	lbz	0, 7(6)				/* the type: low byte of r_info */
	cmpwi	0, 22				/* R_PPC_RELATIVE */
	bne	7f
	lwz	9, 0(6)				/* offset */
	lwz	8, 8(6)				/* addend */
	add	8, 8, 12
	stwx	8, 9, 12
7:	addi	6, 6, 12
	b	6b
8:
#endif
	/* A 16-byte aligned stack, with a null back chain. */
	clrrwi	1, 1, 4
	li	0, 0
	stwu	0, -16(1)
	mtlr	0
	bl	__bsd_start_args
	trap
	.size	_start, . - _start

#include "bsd-asm-notes.h"

	.section .note.GNU-stack,"",@progbits
