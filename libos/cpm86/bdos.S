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

/* uint16_t __cpm_bdos(unsigned fn, uint16_t dx)
 *
 * Calls the BDOS (INT E0h) with CL = fn and DX = dx, and returns AX. The
 * BDOS keeps the segment registers but ES; the registers C code keeps
 * are saved here. */

#define ARG(n)	(4 + (n))(%bp)

	.text
	.globl	___cpm_bdos
___cpm_bdos:
	pushw	%bp
	movw	%sp, %bp
	pushw	%si
	pushw	%di
	pushw	%es
	pushw	%ds
	movw	ARG(0), %cx
	movw	ARG(2), %dx
	int	$0xe0
	popw	%ds
	popw	%es
	popw	%di
	popw	%si
	popw	%bp
	retw

/* uint32_t __cpm_bdos_es(unsigned fn, uint16_t dx)
 *
 * Calls the BDOS as __cpm_bdos does, and returns ES:BX in DX:AX, for the
 * functions that return an address in another segment (27, 31, 52). */

	.globl	___cpm_bdos_es
___cpm_bdos_es:
	pushw	%bp
	movw	%sp, %bp
	pushw	%si
	pushw	%di
	pushw	%es
	pushw	%ds
	movw	ARG(0), %cx
	movw	ARG(2), %dx
	int	$0xe0
	movw	%bx, %ax
	movw	%es, %dx
	popw	%ds
	popw	%es
	popw	%di
	popw	%si
	popw	%bp
	retw

/* void __cpm_farcopy(void *dst, uint16_t off, uint16_t seg, unsigned n)
 *
 * Copies n bytes from seg:off to dst in DS. */

	.globl	___cpm_farcopy
___cpm_farcopy:
	pushw	%bp
	movw	%sp, %bp
	pushw	%si
	pushw	%di
	pushw	%es
	pushw	%ds
	movw	%ds, %ax
	movw	%ax, %es
	movw	ARG(0), %di
	movw	ARG(2), %si
	movw	ARG(6), %cx
	movw	ARG(4), %ds
	cld
	rep movsb
	popw	%ds
	popw	%es
	popw	%di
	popw	%si
	popw	%bp
	retw
