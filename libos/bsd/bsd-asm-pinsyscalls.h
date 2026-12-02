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
 * OpenBSD 7.5 and later let a static program make a system call only from
 * the place its .openbsd.syscalls section names for that call (the kernel
 * reads it through the PT_OPENBSD_SYSCALLS header lld makes). Each entry
 * is the offset of the trap instruction in the program and a call number.
 * All the calls the library makes, in every release it knows, are made
 * from one place: the label .Lbsd_trap in syscall-*.S, which includes
 * this file.
 */

#if defined(__OpenBSD__)
	.section .openbsd.syscalls, "", @progbits
	.p2align 2
	.irp	n, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, \
		19, 20, 23, 24, 25, 33, 36, 37, 38, 39, 40, 41, 43, 46, 47, 48, \
		49, 52, 53, 54, 57, 58, 59, 60, 61, 63, 64, 67, 69, 70, 73, 74, \
		76, 79, 80, 81, 82, 83, 86, 90, 91, 92, 95, 96, 99, 100, 111, 116, \
		117, 120, 121, 122, 123, 124, 126, 127, 128, 132, 136, 137, 138, 147, 166, 167, \
		168, 169, 170, 173, 174, 181, 182, 183, 188, 189, 190, 194, 195, 196, 197, 199, \
		200, 201, 202, 203, 204, 207, 221, 222, 225, 226, 227, 228, 230, 231, 240, 252, \
		254, 255, 256, 257, 258, 259, 263, 271, 272, 288, 289, 290, 291, 292, 293, 295, \
		296, 297, 304, 312
	.long	.Lbsd_trap, \n
	.endr
#endif
