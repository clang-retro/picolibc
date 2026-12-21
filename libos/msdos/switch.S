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
 * void __msdos_switch(void **save_sp, void *new_sp): the thread switch of
 * 16-bit DOS (thread.c). Pushes BP, SI and DI, saves the stack pointer in
 * *save_sp, loads new_sp, pops DI, SI and BP of that thread and returns to
 * it. With near data, a stack pointer is SP; with far data, it is SS:SP,
 * so each thread can have its stack in its own segment. In the far-code
 * models it is a far function.
 */

#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
#define ARG(n)	(10 + (n))(%bp)
#define RETURN	lretw
#else
#define ARG(n)	(8 + (n))(%bp)
#define RETURN	retw
#endif
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
#define FAR_DATA 1
#endif

	.text
	.globl	___msdos_switch
___msdos_switch:
	pushw	%bp
	pushw	%si
	pushw	%di
	movw	%sp, %bp
#ifdef FAR_DATA
	lesw	ARG(0), %bx		/* save_sp */
	movw	%sp, %es:(%bx)
	movw	%ss, %es:2(%bx)
	movw	ARG(4), %ax		/* new_sp: offset, then segment */
	movw	ARG(6), %dx
#ifdef __OS2__
	/* CLI faults at ring 3. A load of SS stops the interrupts until the
	   next instruction ends, on all processors that run OS/2. */
	movw	%dx, %ss
	movw	%ax, %sp
#else
	cli
	movw	%dx, %ss
	movw	%ax, %sp
	sti
#endif
#else
	movw	ARG(0), %bx		/* save_sp */
	movw	%sp, (%bx)
	movw	ARG(2), %sp		/* new_sp */
#endif
	popw	%di
	popw	%si
	popw	%bp
	RETURN
