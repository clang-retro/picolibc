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
 * The context switch of the user-level threads and of <ucontext.h>.
 *
 *   int  __unix_ctx_save(mcontext_t *m)
 *        Saves the callee-saved registers, the stack pointer of the
 *        caller and the return address in m. Returns 0. When
 *        __unix_ctx_load loads m, the call returns again, with val.
 *
 *   void __unix_ctx_load(const mcontext_t *m, int val)
 *        Loads the registers from m and continues at the saved
 *        address. Does not return.
 *
 *   int  getcontext(ucontext_t *ucp)
 *        Does what __unix_ctx_save does with the mcontext_t at the
 *        start of ucp, then jumps to __unix_getcontext_mask(ucp) in
 *        ucontext.c, which saves the signal mask and returns 0.
 *
 *   int  swapcontext(ucontext_t *oucp, const ucontext_t *ucp)
 *        Saves the context in oucp, then jumps to
 *        __unix_swapcontext_finish(oucp, ucp) in ucontext.c.
 *
 *   __unix_ctx_start
 *        The first code of a context from makecontext. It calls
 *        __unix_ctx_main(ucp), with ucp from the CTX_START register.
 *
 * Each "jump" to C is a tail call: the arguments and the return address
 * of the caller stay where they are, so the C function returns to the
 * caller of getcontext or swapcontext.
 */

#include "context.h"

/* XCOFF (AIX on the PowerPC) takes unix-context-xcoff.c in place of this
   file. */
#if !(defined(_AIX) && defined(__powerpc__))

#if defined(__x86_64__)

	.text

	.macro	SAVE64
	movq	%rbx, 0(%rdi)
	movq	%rbp, 8(%rdi)
	movq	%r12, 16(%rdi)
	movq	%r13, 24(%rdi)
	movq	%r14, 32(%rdi)
	movq	%r15, 40(%rdi)
	leaq	8(%rsp), %rdx
	movq	%rdx, CTX_SP(%rdi)
	movq	(%rsp), %rdx
	movq	%rdx, CTX_PC(%rdi)
	stmxcsr	64(%rdi)
	fnstcw	68(%rdi)
	.endm

	.p2align 4
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, @function
__unix_ctx_save:
	endbr64
	SAVE64
	xorl	%eax, %eax
	ret
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 4
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, @function
__unix_ctx_load:
	endbr64
	movq	0(%rdi), %rbx
	movq	8(%rdi), %rbp
	movq	16(%rdi), %r12
	movq	24(%rdi), %r13
	movq	32(%rdi), %r14
	movq	40(%rdi), %r15
	ldmxcsr	64(%rdi)
	fldcw	68(%rdi)
	movl	%esi, %eax
	movq	CTX_SP(%rdi), %rsp
	jmp	*CTX_PC(%rdi)
	.size	__unix_ctx_load, . - __unix_ctx_load

	.p2align 4
	.globl	getcontext
	.type	getcontext, @function
getcontext:
	endbr64
	SAVE64
	jmp	__unix_getcontext_mask
	.size	getcontext, . - getcontext

	.p2align 4
	.globl	swapcontext
	.type	swapcontext, @function
swapcontext:
	endbr64
	SAVE64
	jmp	__unix_swapcontext_finish
	.size	swapcontext, . - swapcontext

	.p2align 4
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, @function
__unix_ctx_start:
	endbr64
	movq	%rbx, %rdi
	call	__unix_ctx_main
	hlt
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__i386__)

	.text

	.macro	SAVE32
	movl	4(%esp), %ecx
	movl	%ebx, 0(%ecx)
	movl	%esi, 8(%ecx)
	movl	%edi, 16(%ecx)
	movl	%ebp, 24(%ecx)
	leal	4(%esp), %edx
	movl	%edx, CTX_SP(%ecx)
	movl	(%esp), %edx
	movl	%edx, CTX_PC(%ecx)
	fnstcw	48(%ecx)
	.endm

	.p2align 4
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, @function
__unix_ctx_save:
	SAVE32
	xorl	%eax, %eax
	ret
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 4
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, @function
__unix_ctx_load:
	movl	4(%esp), %ecx
	movl	8(%esp), %eax
	movl	0(%ecx), %ebx
	movl	8(%ecx), %esi
	movl	16(%ecx), %edi
	movl	24(%ecx), %ebp
	fldcw	48(%ecx)
	movl	CTX_SP(%ecx), %esp
	jmp	*CTX_PC(%ecx)
	.size	__unix_ctx_load, . - __unix_ctx_load

	.p2align 4
	.globl	getcontext
	.type	getcontext, @function
getcontext:
	SAVE32
	jmp	__unix_getcontext_mask
	.size	getcontext, . - getcontext

	.p2align 4
	.globl	swapcontext
	.type	swapcontext, @function
swapcontext:
	SAVE32
	jmp	__unix_swapcontext_finish
	.size	swapcontext, . - swapcontext

	/* The stack pointer is 16-byte aligned here. Keep it aligned at
	 * the call. */
	.p2align 4
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, @function
__unix_ctx_start:
	subl	$12, %esp
	pushl	%ebx
	call	__unix_ctx_main
	hlt
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__mips__)

#if _MIPS_SIM == _ABIO32
#define REG_S sw
#define REG_L lw
#define LA    la
#elif _MIPS_SIM == _ABIN32
#define REG_S sd
#define REG_L ld
#define LA    la
#else
#define REG_S sd
#define REG_L ld
#define LA    dla
#endif

	.text
	.set	noreorder
	.set	nomacro

	.macro	SAVEMIPS
	REG_S	$16, 0($4)
	REG_S	$17, 8($4)
	REG_S	$18, 16($4)
	REG_S	$19, 24($4)
	REG_S	$20, 32($4)
	REG_S	$21, 40($4)
	REG_S	$22, 48($4)
	REG_S	$23, 56($4)
	REG_S	$30, 64($4)
	REG_S	$28, 72($4)
	REG_S	$29, CTX_SP($4)
	REG_S	$31, CTX_PC($4)
#ifdef __mips_hard_float
#if _MIPS_SIM == _ABIO32 && __mips == 1
	/* f20-f31 as 32-bit words: swc1 is in MIPS I, sdc1 is not. */
	swc1	$f20, CTX_FP+0($4)
	swc1	$f21, CTX_FP+4($4)
	swc1	$f22, CTX_FP+8($4)
	swc1	$f23, CTX_FP+12($4)
	swc1	$f24, CTX_FP+16($4)
	swc1	$f25, CTX_FP+20($4)
	swc1	$f26, CTX_FP+24($4)
	swc1	$f27, CTX_FP+28($4)
	swc1	$f28, CTX_FP+32($4)
	swc1	$f29, CTX_FP+36($4)
	swc1	$f30, CTX_FP+40($4)
	swc1	$f31, CTX_FP+44($4)
#elif _MIPS_SIM == _ABIO32 || _MIPS_SIM == _ABIN32
	sdc1	$f20, CTX_FP+0($4)
	sdc1	$f22, CTX_FP+8($4)
	sdc1	$f24, CTX_FP+16($4)
	sdc1	$f26, CTX_FP+24($4)
	sdc1	$f28, CTX_FP+32($4)
	sdc1	$f30, CTX_FP+40($4)
#else
	sdc1	$f24, CTX_FP+0($4)
	sdc1	$f25, CTX_FP+8($4)
	sdc1	$f26, CTX_FP+16($4)
	sdc1	$f27, CTX_FP+24($4)
	sdc1	$f28, CTX_FP+32($4)
	sdc1	$f29, CTX_FP+40($4)
	sdc1	$f30, CTX_FP+48($4)
	sdc1	$f31, CTX_FP+56($4)
#endif
	cfc1	$8, $31
	nop
	sw	$8, 96($4)
#endif
	.endm

	.p2align 2
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, @function
	.ent	__unix_ctx_save
__unix_ctx_save:
	SAVEMIPS
	jr	$31
	 move	$2, $0
	.end	__unix_ctx_save
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 2
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, @function
	.ent	__unix_ctx_load
__unix_ctx_load:
#ifdef __mips_hard_float
	lw	$8, 96($4)
	nop
	ctc1	$8, $31
	nop
#if _MIPS_SIM == _ABIO32 && __mips == 1
	lwc1	$f20, CTX_FP+0($4)
	lwc1	$f21, CTX_FP+4($4)
	lwc1	$f22, CTX_FP+8($4)
	lwc1	$f23, CTX_FP+12($4)
	lwc1	$f24, CTX_FP+16($4)
	lwc1	$f25, CTX_FP+20($4)
	lwc1	$f26, CTX_FP+24($4)
	lwc1	$f27, CTX_FP+28($4)
	lwc1	$f28, CTX_FP+32($4)
	lwc1	$f29, CTX_FP+36($4)
	lwc1	$f30, CTX_FP+40($4)
	lwc1	$f31, CTX_FP+44($4)
#elif _MIPS_SIM == _ABIO32 || _MIPS_SIM == _ABIN32
	ldc1	$f20, CTX_FP+0($4)
	ldc1	$f22, CTX_FP+8($4)
	ldc1	$f24, CTX_FP+16($4)
	ldc1	$f26, CTX_FP+24($4)
	ldc1	$f28, CTX_FP+32($4)
	ldc1	$f30, CTX_FP+40($4)
#else
	ldc1	$f24, CTX_FP+0($4)
	ldc1	$f25, CTX_FP+8($4)
	ldc1	$f26, CTX_FP+16($4)
	ldc1	$f27, CTX_FP+24($4)
	ldc1	$f28, CTX_FP+32($4)
	ldc1	$f29, CTX_FP+40($4)
	ldc1	$f30, CTX_FP+48($4)
	ldc1	$f31, CTX_FP+56($4)
#endif
#endif
	REG_L	$16, 0($4)
	REG_L	$17, 8($4)
	REG_L	$18, 16($4)
	REG_L	$19, 24($4)
	REG_L	$20, 32($4)
	REG_L	$21, 40($4)
	REG_L	$22, 48($4)
	REG_L	$23, 56($4)
	REG_L	$30, 64($4)
	REG_L	$28, 72($4)
	REG_L	$29, CTX_SP($4)
	REG_L	$31, CTX_PC($4)
	move	$2, $5
	/* t9 is the address of the code, which position-independent code
	 * at __unix_ctx_start needs. */
	jr	$31
	 move	$25, $31
	.end	__unix_ctx_load
	.size	__unix_ctx_load, . - __unix_ctx_load

	/* Jump to the C function sym, with t9 set as the ABI wants. gp has
	 * the value of the caller, which is the value for the whole static
	 * program. */
	.macro	TAILCALL sym
	.set	macro
	LA	$25, \sym
	.set	nomacro
	nop
	jr	$25
	 nop
	.endm

	.p2align 2
	.globl	getcontext
	.type	getcontext, @function
	.ent	getcontext
getcontext:
	SAVEMIPS
	TAILCALL __unix_getcontext_mask
	.end	getcontext
	.size	getcontext, . - getcontext

	.p2align 2
	.globl	swapcontext
	.type	swapcontext, @function
	.ent	swapcontext
swapcontext:
	SAVEMIPS
	TAILCALL __unix_swapcontext_finish
	.end	swapcontext
	.size	swapcontext, . - swapcontext

	.p2align 2
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, @function
	.ent	__unix_ctx_start
__unix_ctx_start:
	move	$4, $16
	.set	macro
	LA	$25, __unix_ctx_main
	.set	nomacro
	nop
	jalr	$25
	 nop
	break
	.end	__unix_ctx_start
	.size	__unix_ctx_start, . - __unix_ctx_start

	.set	macro
	.set	reorder

#elif defined(__sparc__)

	.text

	/* ta 3 (ST_FLUSH_WINDOWS) writes the register windows of the
	 * callers to their stacks. The window of the caller of these leaf
	 * functions is in the context itself. */
	.macro	SAVESPARC
	st	%l0, [%o0 + 0]
	st	%l1, [%o0 + 8]
	st	%l2, [%o0 + 16]
	st	%l3, [%o0 + 24]
	st	%l4, [%o0 + 32]
	st	%l5, [%o0 + 40]
	st	%l6, [%o0 + 48]
	st	%l7, [%o0 + 56]
	st	%i0, [%o0 + 64]
	st	%i1, [%o0 + 72]
	st	%i2, [%o0 + 80]
	st	%i3, [%o0 + 88]
	st	%i4, [%o0 + 96]
	st	%i5, [%o0 + 104]
	st	%i6, [%o0 + 112]
	st	%i7, [%o0 + 120]
	st	%sp, [%o0 + CTX_SP]
	st	%o7, [%o0 + CTX_PC]
	.endm

	.p2align 2
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, #function
__unix_ctx_save:
	SAVESPARC
	retl
	 mov	0, %o0
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 2
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, #function
__unix_ctx_load:
	ta	3
	ld	[%o0 + CTX_SP], %sp
	ld	[%o0 + 0], %l0
	ld	[%o0 + 8], %l1
	ld	[%o0 + 16], %l2
	ld	[%o0 + 24], %l3
	ld	[%o0 + 32], %l4
	ld	[%o0 + 40], %l5
	ld	[%o0 + 48], %l6
	ld	[%o0 + 56], %l7
	ld	[%o0 + 64], %i0
	ld	[%o0 + 72], %i1
	ld	[%o0 + 80], %i2
	ld	[%o0 + 88], %i3
	ld	[%o0 + 96], %i4
	ld	[%o0 + 104], %i5
	ld	[%o0 + 112], %i6
	ld	[%o0 + 120], %i7
	ld	[%o0 + CTX_PC], %o7
	retl
	 mov	%o1, %o0
	.size	__unix_ctx_load, . - __unix_ctx_load

	.p2align 2
	.globl	getcontext
	.type	getcontext, #function
getcontext:
	SAVESPARC
	mov	%o7, %g1
	call	__unix_getcontext_mask
	 mov	%g1, %o7
	.size	getcontext, . - getcontext

	.p2align 2
	.globl	swapcontext
	.type	swapcontext, #function
swapcontext:
	SAVESPARC
	mov	%o7, %g1
	call	__unix_swapcontext_finish
	 mov	%g1, %o7
	.size	swapcontext, . - swapcontext

	.p2align 2
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, #function
__unix_ctx_start:
	mov	%l0, %o0
	call	__unix_ctx_main
	 nop
	unimp	0
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__powerpc__)

	.text

	.macro	SAVEPPC
	stw	1, CTX_SP(3)
	mflr	0
	stw	0, CTX_PC(3)
	mfcr	0
	stw	0, 16(3)
	stw	2, 24(3)
	stw	13, 32(3)
	stw	14, 40(3)
	stw	15, 48(3)
	stw	16, 56(3)
	stw	17, 64(3)
	stw	18, 72(3)
	stw	19, 80(3)
	stw	20, 88(3)
	stw	21, 96(3)
	stw	22, 104(3)
	stw	23, 112(3)
	stw	24, 120(3)
	stw	25, 128(3)
	stw	26, 136(3)
	stw	27, 144(3)
	stw	28, 152(3)
	stw	29, 160(3)
	stw	30, 168(3)
	stw	31, 176(3)
#ifndef __NO_FPRS__
	stfd	14, CTX_FP+0(3)
	stfd	15, CTX_FP+8(3)
	stfd	16, CTX_FP+16(3)
	stfd	17, CTX_FP+24(3)
	stfd	18, CTX_FP+32(3)
	stfd	19, CTX_FP+40(3)
	stfd	20, CTX_FP+48(3)
	stfd	21, CTX_FP+56(3)
	stfd	22, CTX_FP+64(3)
	stfd	23, CTX_FP+72(3)
	stfd	24, CTX_FP+80(3)
	stfd	25, CTX_FP+88(3)
	stfd	26, CTX_FP+96(3)
	stfd	27, CTX_FP+104(3)
	stfd	28, CTX_FP+112(3)
	stfd	29, CTX_FP+120(3)
	stfd	30, CTX_FP+128(3)
	stfd	31, CTX_FP+136(3)
	mffs	0
	stfd	0, CTX_FP+144(3)
#endif
	.endm

	.p2align 2
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, @function
__unix_ctx_save:
	SAVEPPC
	li	3, 0
	blr
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 2
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, @function
__unix_ctx_load:
	lwz	0, CTX_PC(3)
	mtlr	0
	lwz	0, 16(3)
	mtcrf	0xff, 0
	lwz	2, 24(3)
	lwz	13, 32(3)
	lwz	14, 40(3)
	lwz	15, 48(3)
	lwz	16, 56(3)
	lwz	17, 64(3)
	lwz	18, 72(3)
	lwz	19, 80(3)
	lwz	20, 88(3)
	lwz	21, 96(3)
	lwz	22, 104(3)
	lwz	23, 112(3)
	lwz	24, 120(3)
	lwz	25, 128(3)
	lwz	26, 136(3)
	lwz	27, 144(3)
	lwz	28, 152(3)
	lwz	29, 160(3)
	lwz	30, 168(3)
	lwz	31, 176(3)
#ifndef __NO_FPRS__
	lfd	0, CTX_FP+144(3)
	mtfsf	0xff, 0
	lfd	14, CTX_FP+0(3)
	lfd	15, CTX_FP+8(3)
	lfd	16, CTX_FP+16(3)
	lfd	17, CTX_FP+24(3)
	lfd	18, CTX_FP+32(3)
	lfd	19, CTX_FP+40(3)
	lfd	20, CTX_FP+48(3)
	lfd	21, CTX_FP+56(3)
	lfd	22, CTX_FP+64(3)
	lfd	23, CTX_FP+72(3)
	lfd	24, CTX_FP+80(3)
	lfd	25, CTX_FP+88(3)
	lfd	26, CTX_FP+96(3)
	lfd	27, CTX_FP+104(3)
	lfd	28, CTX_FP+112(3)
	lfd	29, CTX_FP+120(3)
	lfd	30, CTX_FP+128(3)
	lfd	31, CTX_FP+136(3)
#endif
	lwz	1, CTX_SP(3)
	mr	3, 4
	blr
	.size	__unix_ctx_load, . - __unix_ctx_load

	.p2align 2
	.globl	getcontext
	.type	getcontext, @function
getcontext:
	SAVEPPC
	b	__unix_getcontext_mask
	.size	getcontext, . - getcontext

	.p2align 2
	.globl	swapcontext
	.type	swapcontext, @function
swapcontext:
	SAVEPPC
	b	__unix_swapcontext_finish
	.size	swapcontext, . - swapcontext

	.p2align 2
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, @function
__unix_ctx_start:
	mr	3, 31
	bl	__unix_ctx_main
	trap
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__m68k__)

	.text

	/* clang makes soft-float code for m68k, so there are no
	 * floating-point registers to keep. */
	.macro	SAVE68K
	move.l	(4,%sp), %a0
	movem.l	%d2-%d7/%a2-%a6, (%a0)
	lea	(4,%sp), %a1
	move.l	%a1, (CTX_SP,%a0)
	move.l	(%sp), (CTX_PC,%a0)
	.endm

	.p2align 2
	.globl	__unix_ctx_save
	.type	__unix_ctx_save, @function
__unix_ctx_save:
	SAVE68K
	moveq	#0, %d0
	rts
	.size	__unix_ctx_save, . - __unix_ctx_save

	.p2align 2
	.globl	__unix_ctx_load
	.type	__unix_ctx_load, @function
__unix_ctx_load:
	move.l	(4,%sp), %a0
	move.l	(8,%sp), %d0
	movem.l	(%a0), %d2-%d7/%a2-%a6
	move.l	(CTX_SP,%a0), %sp
	move.l	(CTX_PC,%a0), %a1
	jmp	(%a1)
	.size	__unix_ctx_load, . - __unix_ctx_load

	.p2align 2
	.globl	getcontext
	.type	getcontext, @function
getcontext:
	SAVE68K
	jmp	__unix_getcontext_mask
	.size	getcontext, . - getcontext

	.p2align 2
	.globl	swapcontext
	.type	swapcontext, @function
swapcontext:
	SAVE68K
	jmp	__unix_swapcontext_finish
	.size	swapcontext, . - swapcontext

	.p2align 2
	.globl	__unix_ctx_start
	.type	__unix_ctx_start, @function
__unix_ctx_start:
	move.l	%a2, -(%sp)
	jsr	__unix_ctx_main
	illegal
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__ia64__)

/*
 * IA-64. The register stack: __unix_ctx_save writes the dirty stacked
 * registers to the backing store (flushrs) and keeps ar.bsp, ar.rnat
 * and ar.pfs. __unix_ctx_load drops the stacked registers (loadrs),
 * sets ar.bspstore and ar.rnat, and returns with br.ret: the caller's
 * frame then comes back from the backing store. These functions do not
 * use alloc, so their arguments are in r32 and r33.
 */

	.text

	.macro	CTXSAVE
	;;
	flushrs
	mov	r14 = ar.unat
	mov	r15 = ar.rsc
	;;
	mov	r2 = r32
	add	r3 = 8, r32
	and	r16 = -4, r15
	;;
	st8.spill [r2] = r4, 16
	st8.spill [r3] = r5, 16
	mov	ar.rsc = r16
	;;
	st8.spill [r2] = r6, 16
	st8.spill [r3] = r7, 16
	mov	r17 = ar.bsp
	;;
	mov	r18 = ar.rnat
	st8	[r2] = r12, 16
	st8	[r3] = r13, 16
	;;
	mov	ar.rsc = r15
	mov	r19 = b0
	st8	[r2] = r1, 16
	;;
	st8	[r3] = r19, 16
	mov	r20 = b1
	mov	r21 = b2
	;;
	st8	[r2] = r20, 16
	st8	[r3] = r21, 16
	mov	r20 = b3
	mov	r21 = b4
	;;
	st8	[r2] = r20, 16
	st8	[r3] = r21, 16
	mov	r20 = b5
	mov	r21 = ar.pfs
	;;
	st8	[r2] = r20, 16
	st8	[r3] = r21, 16
	mov	r20 = ar.lc
	;;
	st8	[r2] = r17, 16
	st8	[r3] = r18, 16
	mov	r21 = pr
	;;
	st8	[r2] = r14, 16
	st8	[r3] = r20, 16
	mov	r22 = ar.fpsr
	mov	r23 = ar.unat
	;;
	st8	[r2] = r21, 16
	st8	[r3] = r22, 16
	;;
	st8	[r2] = r23
	add	r2 = CTX_FP, r32
	add	r3 = CTX_FP + 16, r32
	;;
	stf.spill [r2] = f2, 32
	stf.spill [r3] = f3, 32
	;;
	stf.spill [r2] = f4, 32
	stf.spill [r3] = f5, 32
	;;
	stf.spill [r2] = f16, 32
	stf.spill [r3] = f17, 32
	;;
	stf.spill [r2] = f18, 32
	stf.spill [r3] = f19, 32
	;;
	stf.spill [r2] = f20, 32
	stf.spill [r3] = f21, 32
	;;
	stf.spill [r2] = f22, 32
	stf.spill [r3] = f23, 32
	;;
	stf.spill [r2] = f24, 32
	stf.spill [r3] = f25, 32
	;;
	stf.spill [r2] = f26, 32
	stf.spill [r3] = f27, 32
	;;
	stf.spill [r2] = f28, 32
	stf.spill [r3] = f29, 32
	;;
	stf.spill [r2] = f30
	stf.spill [r3] = f31
	mov	ar.unat = r14
	;;
	.endm

	.align	32
	.global	__unix_ctx_save
	.type	__unix_ctx_save, @function
	.proc	__unix_ctx_save
__unix_ctx_save:
	CTXSAVE
	mov	r8 = 0
	br.ret.sptk.many b0
	;;
	.endp	__unix_ctx_save
	.size	__unix_ctx_save, . - __unix_ctx_save

	.align	32
	.global	__unix_ctx_load
	.type	__unix_ctx_load, @function
	.proc	__unix_ctx_load
__unix_ctx_load:
	mov	r14 = ar.rsc
	add	r2 = CTX_NATS, r32
	mov	r30 = r33
	;;
	dep	r15 = 0, r14, 16, 14
	ld8	r16 = [r2]
	mov	r2 = r32
	;;
	and	r15 = -4, r15
	add	r3 = 8, r32
	;;
	mov	ar.rsc = r15
	mov	ar.unat = r16
	;;
	loadrs
	;;
	ld8.fill r4 = [r2], 16
	ld8.fill r5 = [r3], 16
	;;
	ld8.fill r6 = [r2], 16
	ld8.fill r7 = [r3], 16
	;;
	ld8	r12 = [r2], 16
	ld8	r13 = [r3], 16
	;;
	ld8	r1 = [r2], 16
	ld8	r17 = [r3], 16
	;;
	ld8	r18 = [r2], 16
	ld8	r19 = [r3], 16
	;;
	ld8	r20 = [r2], 16
	ld8	r21 = [r3], 16
	;;
	ld8	r22 = [r2], 16
	ld8	r23 = [r3], 16
	;;
	ld8	r24 = [r2], 16
	ld8	r25 = [r3], 16
	;;
	ld8	r26 = [r2], 16
	ld8	r27 = [r3], 16
	;;
	ld8	r28 = [r2]
	ld8	r29 = [r3]
	add	r2 = CTX_FP, r32
	add	r3 = CTX_FP + 16, r32
	;;
	ldf.fill f2 = [r2], 32
	ldf.fill f3 = [r3], 32
	;;
	ldf.fill f4 = [r2], 32
	ldf.fill f5 = [r3], 32
	;;
	ldf.fill f16 = [r2], 32
	ldf.fill f17 = [r3], 32
	;;
	ldf.fill f18 = [r2], 32
	ldf.fill f19 = [r3], 32
	;;
	ldf.fill f20 = [r2], 32
	ldf.fill f21 = [r3], 32
	;;
	ldf.fill f22 = [r2], 32
	ldf.fill f23 = [r3], 32
	;;
	ldf.fill f24 = [r2], 32
	ldf.fill f25 = [r3], 32
	;;
	ldf.fill f26 = [r2], 32
	ldf.fill f27 = [r3], 32
	;;
	ldf.fill f28 = [r2], 32
	ldf.fill f29 = [r3], 32
	;;
	ldf.fill f30 = [r2]
	ldf.fill f31 = [r3]
	mov	ar.bspstore = r24
	;;
	mov	ar.rnat = r25
	mov	b0 = r17
	mov	b1 = r18
	;;
	mov	b2 = r19
	mov	b3 = r20
	mov	ar.pfs = r23
	;;
	mov	b4 = r21
	mov	b5 = r22
	mov	ar.lc = r27
	;;
	mov	ar.unat = r26
	mov	ar.fpsr = r29
	mov	pr = r28, -1
	;;
	mov	ar.rsc = r14
	mov	r8 = r30
	invala
	;;
	br.ret.sptk.many b0
	;;
	.endp	__unix_ctx_load
	.size	__unix_ctx_load, . - __unix_ctx_load

	.align	32
	.global	getcontext
	.type	getcontext, @function
	.proc	getcontext
getcontext:
	CTXSAVE
	br.sptk.many __unix_getcontext_mask
	;;
	.endp	getcontext
	.size	getcontext, . - getcontext

	.align	32
	.global	swapcontext
	.type	swapcontext, @function
	.proc	swapcontext
swapcontext:
	CTXSAVE
	br.sptk.many __unix_swapcontext_finish
	;;
	.endp	swapcontext
	.size	swapcontext, . - swapcontext

/* The first frame of a new context: rp is 0, so the unwinder stops here. */
	.align	32
	.global	__unix_ctx_start
	.type	__unix_ctx_start, @function
	.proc	__unix_ctx_start
__unix_ctx_start:
	.prologue
	.save	rp, r0
	alloc	r2 = ar.pfs, 0, 0, 1, 0
	.body
	;;
	mov	r32 = r4
	br.call.sptk.many b0 = __unix_ctx_main
	;;
	break	0
	;;
	.endp	__unix_ctx_start
	.size	__unix_ctx_start, . - __unix_ctx_start

#elif defined(__I86__)

	/* 16-bit DOS. The C names have an underscore at the start. The
	 * argument pointers are near (2 bytes) or, with far data, far
	 * (4 bytes). With far code, the return addresses are far and the
	 * calls to C go through the segment of the function. */
#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
#define RA	4	/* the size of a return address */
#define RETURN	lretw
#define JUMP(f)	ljmpw $f@SEG, $f
#define CALL(f)	lcallw $f@SEG, $f
#else
#define RA	2
#define RETURN	retw
#define JUMP(f)	jmp f
#define CALL(f)	callw f
#endif
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
#define LOADPTR(off)	lesw off(%bp), %bx
#else
#define LOADPTR(off)	movw off(%bp), %bx; pushw %ds; popw %es
#endif

	.text

	/* Saves si, di, bp, ds, the stack pointer of the caller (after
	 * the return) and the return address in the mcontext_t of the
	 * first argument. Changes ax, bx and es. */
	.macro	SAVE16
	pushw	%bp
	movw	%sp, %bp
	LOADPTR(2 + RA)
	movw	%si, %es:0(%bx)
	movw	%di, %es:2(%bx)
	movw	0(%bp), %ax
	movw	%ax, %es:CTX_BP(%bx)
	movw	%ds, %es:6(%bx)
	leaw	2 + RA(%bp), %ax
	movw	%ax, %es:CTX_SP(%bx)
	movw	%ss, %es:CTX_SP + 2(%bx)
	movw	2(%bp), %ax
	movw	%ax, %es:CTX_PC(%bx)
#if RA == 4
	movw	4(%bp), %ax
#else
	movw	%cs, %ax
#endif
	movw	%ax, %es:CTX_PC + 2(%bx)
	popw	%bp
	.endm

	.globl	___unix_ctx_save
___unix_ctx_save:
	SAVE16
	xorw	%ax, %ax
	RETURN

	/* Loads the registers and continues at the saved address, with
	 * the return value val in ax. */
	.globl	___unix_ctx_load
___unix_ctx_load:
	movw	%sp, %bp
	LOADPTR(RA)
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
	movw	RA + 4(%bp), %ax
#else
	movw	RA + 2(%bp), %ax
#endif
	movw	%es:0(%bx), %si
	movw	%es:2(%bx), %di
	movw	%es:CTX_BP(%bx), %bp
	movw	%es:CTX_SP(%bx), %cx
	movw	%es:CTX_SP + 2(%bx), %dx
	cli
	movw	%dx, %ss
	movw	%cx, %sp
	sti
#if RA == 4
	pushw	%es:CTX_PC + 2(%bx)
#endif
	pushw	%es:CTX_PC(%bx)
	movw	%es:6(%bx), %ds
	RETURN

	.globl	_getcontext
_getcontext:
	SAVE16
	JUMP(___unix_getcontext_mask)

	.globl	_swapcontext
_swapcontext:
	SAVE16
	JUMP(___unix_swapcontext_finish)

	/* The ucontext_t pointer is in si, or with far data in di:si. */
	.globl	___unix_ctx_start
___unix_ctx_start:
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
	pushw	%di
#endif
	pushw	%si
	CALL(___unix_ctx_main)
1:	hlt
	jmp	1b

#endif

#ifndef __I86__
	.section .note.GNU-stack,"",@progbits
#endif

#endif /* !(_AIX && __powerpc__) */
