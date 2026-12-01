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

/* Absolute disk reads and writes (INT 25h and 26h) for absread and
 * abswrite. These interrupts return with the flags still on the stack and
 * can change every register but the segment registers, thus they are in
 * assembly. */

#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
#define ARG(n)	(6 + (n))(%bp)
#define RETURN	lretw
#else
#define ARG(n)	(4 + (n))(%bp)
#define RETURN	retw
#endif

	.text

/* uint32_t __msdos_absio(unsigned write, unsigned drive, unsigned count,
 *                        unsigned sector, void __far *buf)
 * Do INT 25h (WRITE 0) or INT 26h with AL = DRIVE, CX = COUNT,
 * DX = SECTOR and DS:BX = BUF. Return 0, or 0x10000 plus AX on error. */
	.globl	___msdos_absio
___msdos_absio:
	pushw	%bp
	movw	%sp, %bp
	pushw	%si
	pushw	%di
	pushw	%ds
	movw	ARG(0), %si
	movw	ARG(2), %ax
	movw	ARG(4), %cx
	movw	ARG(6), %dx
	movw	ARG(8), %bx
	movw	ARG(10), %ds
	pushw	%bp
	testw	%si, %si
	jnz	1f
	int	$0x25
	jmp	2f
1:	int	$0x26
	/* Remove the flags that DOS left; POP keeps the carry flag. */
2:	popw	%si
	popw	%bp
	sbbw	%dx, %dx
	jc	3f
	xorw	%ax, %ax
3:	andw	$1, %dx
	popw	%ds
	popw	%di
	popw	%si
	popw	%bp
	RETURN
