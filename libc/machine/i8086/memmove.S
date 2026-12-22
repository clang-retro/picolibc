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
 * void *memmove(void *d, const void *s, size_t n): copy n bytes from s
 * to d. The areas can overlap: when d is above s, the copy goes from the
 * end to the start. With far data, the test uses the linear addresses.
 */

#include "i86asm.h"

#ifndef __HUGE__
FUNCTION(_memmove)
	ENTER
#ifdef FAR_DATA
	/* DX:AX = the linear address of d minus the linear address of s. */
	movw	ARG(2), %ax		/* segment of d */
	subw	ARG(PTR + 2), %ax	/* minus the segment of s */
	sbbw	%dx, %dx
	movw	$4, %cx
1:	shlw	%ax
	rclw	%dx
	loop	1b
	addw	ARG(0), %ax
	adcw	$0, %dx
	subw	ARG(PTR), %ax
	sbbw	$0, %dx
	movw	%dx, %bx
	orw	%ax, %bx
	jz	3f			/* d is s: nothing to do */
	movb	$0, %bl			/* BL = 0: copy forward */
	testw	%dx, %dx
	js	5f			/* d is below s */
#else
	movw	ARG(0), %ax
	subw	ARG(PTR), %ax
	jz	3f			/* d is s: nothing to do */
	movb	$0, %bl			/* BL = 0: copy forward */
	jb	5f			/* d is below s */
#endif
	movb	$1, %bl			/* BL = 1: d is above s, copy back */
5:	movw	ARG(2 * PTR), %cx
	LOAD_ESDI(0)
	LOAD_DSSI(PTR)
	testb	%bl, %bl
	jz	2f
	/* Copy from the end: the odd byte first, then words. */
	std
	addw	%cx, %si
	decw	%si
	addw	%cx, %di
	decw	%di
	shrw	%cx
	jnc	4f
	movsb
4:	decw	%si
	decw	%di
	rep	movsw
	cld
	jmp	3f
2:	COPY_FORWARD
3:	RESULT_PTR(0)
	LEAVE
#endif
