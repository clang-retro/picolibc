/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * memset in the Motorola syntax that LLVM's assembler reads. A byte loop
 * with dbra costs two instructions for each byte. The C byte loop that
 * clang makes at -Oz costs four to six.
 */
#include <picolibc.h>

	.section .text.memset,"ax",@progbits
	.type	memset,@function
	.globl	memset

/*
 * void *memset(void *s, int c, size_t n)
 *
 * Set n bytes at s to the low byte of c. Return s.
 */
memset:
	move.l	(4,%sp),%a0
	move.l	(8,%sp),%d1
	move.l	(12,%sp),%d0
	beq	3f
	/*
	 * dbra counts only the low word of d0. Count n - 1 = H * 65536 + L:
	 * the inner loop sets L + 1 bytes, then 65536 bytes for each of H.
	 */
	sub.l	#1,%d0
1:
	move.b	%d1,(%a0)+
	/*
	 * dbra %d0,1b. LLVM's assembler does not know dbra, so give its
	 * code: 0x51c8 + the register, then the displacement from the
	 * displacement word to 1b (-4, over the 2-byte move.b and the
	 * dbra opcode word).
	 */
	.short	0x51c8, 0xfffc
	sub.l	#0x10000,%d0
	bcc	1b
3:
	move.l	(4,%sp),%d0
	move.l	%d0,%a0
	rts
	.size	memset,.-memset

	.section .note.GNU-stack,"",@progbits
