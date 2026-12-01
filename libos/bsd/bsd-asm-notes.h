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
 * The ELF notes that tell the kernel which system the program is for,
 * for the start code (crt1-*.S) of all CPUs, which includes this file.
 *
 * NetBSD's kernel runs an ELF program as a NetBSD one only with the
 * NT_NETBSD_IDENT note, which gives the release the program was built
 * for (here 1.5; the kernel only records it).
 *
 * OpenBSD's kernel runs an ELF program as an OpenBSD one with its ident
 * note or the OpenBSD OS/ABI byte in the ELF header, which lld also
 * writes. The oldest ELF releases look only for the note.
 *
 * FreeBSD's kernel uses the FreeBSD OS/ABI byte in the ELF header, which
 * the assembler writes.
 */

#if defined(__NetBSD__)
	.section .note.netbsd.ident, "a", @note
	.p2align 2
	.long	7
	.long	4
	.long	1
	.asciz	"NetBSD"
	.p2align 2
	.long	105000000
#endif

#if defined(__OpenBSD__)
	.section .note.openbsd.ident, "a", @note
	.p2align 2
	.long	8
	.long	4
	.long	1
	.asciz	"OpenBSD"
	.long	0
#endif
