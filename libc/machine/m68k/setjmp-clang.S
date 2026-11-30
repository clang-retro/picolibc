/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * setjmp and longjmp in the Motorola syntax that LLVM's assembler reads.
 * The jmp_buf layout is that of setjmp.S: the stack pointer at 8, the
 * return address at 12, and d2-d7/a2-a6 from 20.
 */
#include <picolibc.h>

/*
 * Mach-O (NeXTSTEP) has no .type, .size or ELF section flags, and C names
 * have a leading underscore there. (";" starts a comment, so each
 * directive is on its own line.)
 */
#ifdef __MACH__
#define setjmp _setjmp
#define longjmp _longjmp
	.text
#else
	.section .text.setjmp,"ax",@progbits
	.type	setjmp,@function
#endif
	.globl	setjmp
setjmp:
	move.l	(4,%sp),%a0
	move.l	(%sp),(12,%a0)
	move.l	%sp,(8,%a0)
	movem.l	%d2-%d7/%a2-%a6,(20,%a0)
	moveq	#0,%d0
	rts
#ifndef __MACH__
	.size	setjmp,.-setjmp

	.section .text.longjmp,"ax",@progbits
	.type	longjmp,@function
#endif
	.globl	longjmp
longjmp:
	move.l	(4,%sp),%a0
	move.l	(8,%sp),%d0
	bne	1f
	moveq	#1,%d0
1:
	movem.l	(20,%a0),%d2-%d7/%a2-%a6
	move.l	(8,%a0),%sp
	move.l	(12,%a0),(%sp)
	rts
#ifndef __MACH__
	.size	longjmp,.-longjmp

	.section .note.GNU-stack,"",@progbits
#endif
