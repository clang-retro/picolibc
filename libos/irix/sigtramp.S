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
 * The signal trampoline that sigaction gives the IRIX kernel. The kernel
 * calls it for each caught signal with the signal in a0, the siginfo_t in
 * a1, the ucontext_t in a2 and the handler in a3. gp and t9 can have any
 * value, so they are loaded here from absolute addresses (the program is
 * static), as crt1.S does. Then __svr4_sigtramp (libos/unix/svr4-sig.c)
 * does the work and returns to the interrupted code with setcontext.
 */

	.text
	.globl	__irix_sigtramp
	.ent	__irix_sigtramp
	.type	__irix_sigtramp, @function
	.set	noreorder
__irix_sigtramp:
	lui	$gp, %hi(_gp)
	addiu	$gp, $gp, %lo(_gp)
	lui	$25, %hi(__svr4_sigtramp)
	addiu	$25, $25, %lo(__svr4_sigtramp)
	jr	$25
	nop
	.end	__irix_sigtramp
	.size	__irix_sigtramp, . - __irix_sigtramp
	.set	reorder

	.section .note.GNU-stack,"",@progbits
