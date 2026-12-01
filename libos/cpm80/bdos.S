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

/* uint16_t __cpm_bdos(unsigned fn, uint16_t de)
 *
 * Calls the BDOS at 0005h with C = fn and DE = de, and returns BA, which
 * CP/M 2.2 and later also leave in HL; byte results are in the low byte.
 * C code keeps BC and IX across calls, so BC is saved here, and some
 * BIOSes change IX and IY, so they are saved too on the Z80. */

	.text
	.globl	__cpm_bdos
__cpm_bdos:
	push	bc
#ifdef __z80__
	push	ix
	push	iy
#endif
	ld	c, l
	call	5
	ld	l, a
	ld	h, b
#ifdef __z80__
	pop	iy
	pop	ix
#endif
	pop	bc
	ret

/* uint16_t __cpm_call(uint16_t addr, uint16_t bc, uint16_t de)
 *
 * Calls address addr with BC = bc, DE = de and A = the low byte of bc,
 * and returns HL. A is put in __cpm_call_a. With addr 5 this calls the
 * BDOS and keeps HL; with an entry of the BIOS jump vector it calls the
 * BIOS. addr is in HL, bc in DE and de on the stack, above the return
 * address. BC, IX and IY are saved as in __cpm_bdos. */

	.globl	__cpm_call
__cpm_call:
	push	bc
#ifdef __z80__
	push	ix
	push	iy
#define CALL_SAVED 6
#else
#define CALL_SAVED 2
#endif
	push	hl
	/* de is above the saved registers, addr and the return address. */
	ld	hl, CALL_SAVED + 4
	add	hl, sp
	ld	c, (hl)
	inc	hl
	ld	b, (hl)
	/* Swap them: BC = bc, DE = de. */
	push	de
	push	bc
	pop	de
	pop	bc
	pop	hl
	ld	a, c
	call	1f
	ld	(__cpm_call_a), a
#ifdef __z80__
	pop	iy
	pop	ix
#endif
	pop	bc
	ret
1:	jp	(hl)

	.bss
	.globl	__cpm_call_a
__cpm_call_a:
	.zero	1
