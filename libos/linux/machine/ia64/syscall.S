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
 * long syscall(long number, ...) for Linux on IA-64.
 *
 * The kernel takes the system call number in r15 and the arguments in
 * the output registers of the current frame. On entry this frame has
 * no local registers, so r32 is the number and r33 to r38 are the
 * arguments. Allocate eight registers, so that each of them is in the
 * frame even when the caller passed fewer, and move the arguments down
 * by one.
 *
 * The kernel returns the result in r8. On an error it sets r10 to -1
 * and puts the positive error number in r8. _syscall_error takes the
 * negative error number, as the other Linux ports give it.
 */

        .section .text.syscall, "ax", @progbits
        .align  32
        .global syscall#
        .type   syscall#, @function
        .proc   syscall#
syscall:
        alloc   r2 = ar.pfs, 0, 0, 8, 0
        mov     r15 = r32
        mov     r32 = r33
        mov     r33 = r34
        mov     r34 = r35
        mov     r35 = r36
        mov     r36 = r37
        mov     r37 = r38
        ;;
        break.i 0x100000
        ;;
        cmp.eq  p6, p0 = -1, r10
        ;;
(p6)    sub     r32 = r0, r8
(p6)    br.cond.spnt.few _syscall_error#
        br.ret.sptk.many b0
        .endp   syscall#
        .size   syscall#, . - syscall#
