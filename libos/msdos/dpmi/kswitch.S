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
 * The process switches of the kernel of 32-bit DOS (kernel32.c).
 *
 * All processes run the same program at the same addresses. A switch
 * keeps the registers on the stack of the process, copies the memory of
 * the process to its save area and the memory of the next process back,
 * on the stack of the kernel, which no process has. struct k32_state
 * starts with busy, slice and the EIP of a stopped process; struct k32_proc
 * starts with the saved ESP and the value that the switch returns to it.
 */

	.set	K_BUSY, 0
	.set	K_SLICE, 4
	.set	K_EIP, 8
	.set	P_ESP, 0
	.set	P_RESUME, 4

	.text

/*
 * int __msdos_kswap(uint32_t *save, struct k32_proc *next): keeps the
 * registers that a C function must keep, the x87 control word and ESP in
 * *save (no save when save is a null pointer: the running process ended),
 * then __msdos_kload(next, saved) swaps the memory on the kernel stack.
 * Returns on the stack of next, with the resume value of next.
 */
	.globl	__msdos_kswap
__msdos_kswap:
	movl	4(%esp), %eax
	movl	8(%esp), %edx
	pushl	%ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	subl	$4, %esp
	fnstcw	(%esp)
	xorl	%ecx, %ecx
	testl	%eax, %eax
	jz	1f
	movl	%esp, (%eax)
	incl	%ecx
1:	movl	__msdos_kstack_top, %esp
	pushl	%ecx
	pushl	%edx
	call	__msdos_kload
	movl	P_ESP(%eax), %esp
	movl	P_RESUME(%eax), %eax
	fldcw	(%esp)
	addl	$4, %esp
	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret

/*
 * int __msdos_kfork(struct k32_proc *child): keeps the registers, the x87
 * control word and ESP in child, with the resume value 0, then
 * __msdos_ksnapshot(child) copies the memory of the running process to
 * the save area of child. Returns the value of __msdos_ksnapshot in the
 * parent, and 0 in the child when it runs the first time.
 */
	.globl	__msdos_kfork
__msdos_kfork:
	movl	4(%esp), %eax
	pushl	%ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	subl	$4, %esp
	fnstcw	(%esp)
	movl	%esp, P_ESP(%eax)
	movl	$0, P_RESUME(%eax)
	pushl	%eax
	call	__msdos_ksnapshot
	addl	$8, %esp
	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret

/*
 * The handler of IRQ 0 (INT 08h). When the time slice of the running
 * process ended and the timer stopped the code of the program on its own
 * stack, the handler changes the return address to __msdos_ktramp, which
 * switches processes. Then it goes to the previous handler. It runs with
 * interrupts off, with DS unknown: it loads the data selector of the
 * program from __msdos_ktimer_ds, in the code segment.
 */
	.globl	__msdos_ktimer_ds, __msdos_kold08, __msdos_ktimer
	.p2align 2
__msdos_kold08:
	.long	0
	.word	0
__msdos_ktimer_ds:
	.word	0

__msdos_ktimer:
	pushl	%eax
	pushl	%ebx
	pushl	%ds
	movw	%cs:__msdos_ktimer_ds, %ax
	movw	%ax, %ds
	movl	__msdos_kstate, %ebx
	testl	%ebx, %ebx
	jz	9f
	cmpl	$0, K_BUSY(%ebx)
	jne	9f
	decl	K_SLICE(%ebx)
	jg	9f
	/* The stack of the program (a host stack has another selector), and
	 * the code of the program. The frame: EIP at 12, CS at 16. */
	movw	%ss, %ax
	cmpw	%cs:__msdos_ktimer_ds, %ax
	jne	9f
	movw	%cs, %ax
	cmpw	16(%esp), %ax
	jne	9f
	movl	12(%esp), %eax
	movl	%eax, K_EIP(%ebx)
	movl	$1, K_BUSY(%ebx)
	movl	$__msdos_ktramp, 12(%esp)
9:	popl	%ds
	popl	%ebx
	popl	%eax
	ljmp	*%cs:__msdos_kold08

/*
 * The timer handler returns here instead of to the stopped code. Keeps
 * all the registers, the flags and the state of the coprocessor, calls
 * __msdos_kpreempt, which switches processes, then returns to the stopped
 * code.
 */
__msdos_ktramp:
	subl	$4, %esp
	pushfl
	pushal
	movl	__msdos_kstate, %eax
	movl	K_EIP(%eax), %eax
	movl	%eax, 36(%esp)
	cld
	subl	$108, %esp
	fnsave	(%esp)
	call	__msdos_kpreempt
	frstor	(%esp)
	addl	$108, %esp
	popal
	popfl
	ret
