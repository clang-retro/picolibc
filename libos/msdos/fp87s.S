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

/* The x87 instructions of fp87.c. The words go through the stack (SS:BP),
 * which needs no data segment. FNINIT, FNSTSW and FNSTCW do not wait, thus
 * a computer without an x87 does not stop on them. */

#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
#define ARG(n)	(6 + (n))(%bp)
#define RETURN	lretw
#else
#define ARG(n)	(4 + (n))(%bp)
#define RETURN	retw
#endif

	.text

/* unsigned __msdos_x87_init(void): FNINIT, then return the status word,
 * which is 0 when there is an x87 and 0x5A5A when there is none. */
	.globl	___msdos_x87_init
___msdos_x87_init:
	pushw	%bp
	movw	%sp, %bp
	movw	$0x5a5a, %ax
	pushw	%ax
	fninit
	fnstsw	-2(%bp)
	movw	$100, %cx	/* time for an 8087 to store the word */
1:	loop	1b
	popw	%ax
	popw	%bp
	RETURN

/* unsigned __msdos_x87_getcw(void): the control word. */
	.globl	___msdos_x87_getcw
___msdos_x87_getcw:
	pushw	%bp
	movw	%sp, %bp
	pushw	%ax
	fnstcw	-2(%bp)
	fwait
	popw	%ax
	popw	%bp
	RETURN

/* void __msdos_x87_setcw(unsigned cw): load the control word. */
	.globl	___msdos_x87_setcw
___msdos_x87_setcw:
	pushw	%bp
	movw	%sp, %bp
	fldcw	ARG(0)
	fwait
	popw	%bp
	RETURN

/* unsigned __msdos_x87_getsw(void): the status word. */
	.globl	___msdos_x87_getsw
___msdos_x87_getsw:
	pushw	%bp
	movw	%sp, %bp
	pushw	%ax
	fnstsw	-2(%bp)
	fwait
	popw	%ax
	popw	%bp
	RETURN

/* void __msdos_x87_clex(void): clear the exceptions. */
	.globl	___msdos_x87_clex
___msdos_x87_clex:
	fnclex
	RETURN
