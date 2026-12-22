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
 * Macros for the assembly string functions of 16-bit real mode. These
 * functions use the C calling convention of clang: the arguments are on
 * the stack, the caller pops them, the result is in AX (a near pointer or
 * an int) or DX:AX (a far pointer), and SI, DI, BP, DS and SS are kept.
 * ES and the flags are not kept. The direction flag is clear on entry and
 * on return.
 *
 * In the far-code models (medium, large, huge) the functions are far. In
 * the far-data models (compact, large) pointers are far: LES and LDS load
 * them. The huge models use the C functions, which handle huge pointers.
 */

#ifndef I86ASM_H
#define I86ASM_H

#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
#define RA	4	/* bytes of the return address */
#define RET	lretw
#else
#define RA	2
#define RET	retw
#endif
#if defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
#define FAR_DATA 1
#define PTR	4	/* words of a data pointer, times 2 */
#else
#define PTR	2
#endif

/* The argument at byte offset N, after "pushw %bp; movw %sp, %bp". */
#define ARG(n)	(RA + 2 + (n))(%bp)

/* Start the public function NAME (the C name, with the underscore). */
#define FUNCTION(name)	.text; .globl name; name:

/* Save BP, SI, DI (and DS for far data) and make BP the frame pointer. */
#ifdef FAR_DATA
#define ENTER	pushw %bp; movw %sp, %bp; pushw %si; pushw %di; pushw %ds
#define LEAVE	popw %ds; popw %di; popw %si; popw %bp; RET
#else
#define ENTER	pushw %bp; movw %sp, %bp; pushw %si; pushw %di
#define LEAVE	popw %di; popw %si; popw %bp; RET
#endif

/* ES:DI = the pointer argument at byte offset N. */
#ifdef FAR_DATA
#define LOAD_ESDI(n)	lesw ARG(n), %di
#define LOAD_DSSI(n)	ldsw ARG(n), %si
#define LOAD_ESSI(n)	lesw ARG(n), %si
/* The result: the pointer argument at byte offset N, in DX:AX. */
#define RESULT_PTR(n)	movw ARG(n), %ax; movw ARG((n) + 2), %dx
#else
#define LOAD_ESDI(n)	movw ARG(n), %di; pushw %ds; popw %es
#define LOAD_DSSI(n)	movw ARG(n), %si
#define LOAD_ESSI(n)	movw ARG(n), %si; pushw %ds; popw %es
#define RESULT_PTR(n)	movw ARG(n), %ax
#endif

/*
 * Copy CX bytes from DS:SI to ES:DI, forward: words first, then the odd
 * byte.
 */
#define COPY_FORWARD	shrw %cx; rep movsw; adcw %cx, %cx; rep movsb

#endif
