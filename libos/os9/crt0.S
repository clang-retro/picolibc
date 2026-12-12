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
 * Startup code for OS-9/68K and CD-RTOS (Philips CD-i) programs.
 *
 * F$Fork starts the program at the execution offset of its module with:
 *   a3 = the program module
 *   a5 = sp = the parameter string, which ends in a carriage return
 *   d5 = the size of the parameter string
 *   a6 = the data area, plus 0x8000
 * The kernel has copied the initialized data into the data area and
 * relocated its addresses. The code reaches the data area through a6, which
 * must not change.
 */

	.section .text.startup,"ax",@progbits
	.globl	_start
	.type	_start,@function
_start:
	/* Clear the bss. os9.ld aligns its ends to 2 bytes. */
	lea	(__bss_end-0x8000,%a6),%a0
	move.l	%a0,%d0
	lea	(__bss_start-0x8000,%a6),%a0
	sub.l	%a0,%d0			/* d0 = the size of the bss */
	bra	.Lcheck
.Lclear:
	clr.w	(%a0)+
.Lcheck:
	sub.l	#2,%d0
	bcc	.Lclear

	move.l	%a3,(__os9_module-0x8000,%a6)
	move.l	%a5,(__os9_params-0x8000,%a6)
	move.l	%d5,(__os9_param_size-0x8000,%a6)
	jsr	(__os9_start@PLT,%pc)	/* does not return; a thunk if it is far */
	.size	_start,.-_start

	.section .bss.__os9_start_regs,"aw",@nobits
	.p2align 1
	.globl	__os9_module
	.globl	__os9_params
	.globl	__os9_param_size
__os9_module:
	.zero	4
__os9_params:
	.zero	4
__os9_param_size:
	.zero	4

	.section .note.GNU-stack,"",@progbits
