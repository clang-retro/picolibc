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
 * setjmp and longjmp for IA-64.
 *
 * The jmp_buf has 64 eight-byte words (_JBLEN in machine/setjmp.h). It
 * needs 8-byte alignment only: the floating-point registers are stored
 * as an exponent word (getf.exp) and a significand word (getf.sig), not
 * with stf.spill, which needs 16-byte alignment.
 *
 * Word   Contents
 *  0     sp (r12)
 *  1     return address (b0)
 *  2     gp (r1)
 *  3     ar.pfs: the frame marker of the caller of setjmp
 *  4     ar.lc
 *  5     pr
 *  6     ar.fpsr
 *  7     ar.unat of the caller
 *  8     ar.bsp after flushrs
 *  9     ar.rnat
 * 10     ar.rsc
 * 11     ar.unat with the NaT bits of r4 to r7 (from st8.spill)
 * 12-15  r4 to r7
 * 16-20  b1 to b5
 * 21-60  f2 to f5 and f16 to f31: exponent, then significand
 *
 * setjmp does not allocate a register frame. Thus ar.bsp on entry is
 * the address in the backing store just after the stacked registers of
 * the caller. longjmp sets ar.bspstore to that address, and then returns
 * with the saved ar.pfs. The return restores the frame of the caller of
 * setjmp from the backing store, where flushrs in setjmp wrote it.
 */

/* Store the exponent and the significand of floating-point register f. */
        .macro  savefr f
        getf.exp r16 = \f
        getf.sig r17 = \f
        ;;
        st8     [r2] = r16, 8
        ;;
        st8     [r2] = r17, 8
        ;;
        .endm

/* Load register f from an exponent word and a significand word. */
        .macro  loadfr f
        ld8     r16 = [r2], 8
        ;;
        ld8     r17 = [r2], 8
        ;;
        setf.exp \f = r16
        setf.sig f6 = r17
        ;;
        fmerge.se \f = \f, f6
        ;;
        .endm

        .text
        .align  32
        .global setjmp#
        .type   setjmp#, @function
        .proc   setjmp#
setjmp:
        mov     r2 = r32
        mov     r26 = ar.unat
        mov     r17 = ar.fpsr
        mov     r18 = ar.pfs
        mov     r19 = ar.lc
        mov     r20 = pr
        mov     r21 = b0
        ;;
        st8     [r2] = r12, 8           /* 0: sp */
        ;;
        st8     [r2] = r21, 8           /* 1: b0 */
        ;;
        st8     [r2] = r1, 8            /* 2: gp */
        ;;
        st8     [r2] = r18, 8           /* 3: ar.pfs */
        ;;
        st8     [r2] = r19, 8           /* 4: ar.lc */
        ;;
        st8     [r2] = r20, 8           /* 5: pr */
        ;;
        st8     [r2] = r17, 8           /* 6: ar.fpsr */
        ;;
        st8     [r2] = r26, 8           /* 7: ar.unat of the caller */
        ;;
        /* Write the dirty stacked registers to the backing store. */
        flushrs
        ;;
        mov     r22 = ar.rsc
        ;;
        mov     ar.rsc = 0              /* enforced lazy mode */
        ;;
        mov     r23 = ar.bsp
        mov     r24 = ar.rnat
        ;;
        mov     ar.rsc = r22
        ;;
        st8     [r2] = r23, 8           /* 8: ar.bsp */
        ;;
        st8     [r2] = r24, 8           /* 9: ar.rnat */
        ;;
        st8     [r2] = r22, 8           /* 10: ar.rsc */
        ;;
        add     r3 = 8, r2              /* 12: r4 to r7 */
        ;;
        st8.spill [r3] = r4, 8
        ;;
        st8.spill [r3] = r5, 8
        ;;
        st8.spill [r3] = r6, 8
        ;;
        st8.spill [r3] = r7, 8
        ;;
        mov     r25 = ar.unat
        ;;
        st8     [r2] = r25              /* 11: ar.unat after the spills */
        mov     r2 = r3                 /* 16: b1 to b5 */
        mov     r16 = b1
        mov     r17 = b2
        mov     r18 = b3
        mov     r19 = b4
        mov     r20 = b5
        ;;
        st8     [r2] = r16, 8
        ;;
        st8     [r2] = r17, 8
        ;;
        st8     [r2] = r18, 8
        ;;
        st8     [r2] = r19, 8
        ;;
        st8     [r2] = r20, 8
        ;;
        savefr  f2
        savefr  f3
        savefr  f4
        savefr  f5
        savefr  f16
        savefr  f17
        savefr  f18
        savefr  f19
        savefr  f20
        savefr  f21
        savefr  f22
        savefr  f23
        savefr  f24
        savefr  f25
        savefr  f26
        savefr  f27
        savefr  f28
        savefr  f29
        savefr  f30
        savefr  f31
        mov     ar.unat = r26           /* undo the NaT bits of the spills */
        mov     r8 = 0
        br.ret.sptk.many b0
        .endp   setjmp#
        .size   setjmp#, . - setjmp#

/*
 * longjmp(env, val): return from setjmp again, with val (1 if val is 0).
 */
        .align  32
        .global longjmp#
        .type   longjmp#, @function
        .proc   longjmp#
longjmp:
        mov     r2 = r32
        mov     r8 = r33
        ;;
        cmp.eq  p6, p0 = 0, r8
        ;;
(p6)    mov     r8 = 1
        ld8     r18 = [r2], 8           /* 0: sp */
        ;;
        ld8     r19 = [r2], 8           /* 1: b0 */
        ;;
        ld8     r20 = [r2], 8           /* 2: gp */
        ;;
        ld8     r21 = [r2], 8           /* 3: ar.pfs */
        ;;
        ld8     r22 = [r2], 8           /* 4: ar.lc */
        ;;
        ld8     r23 = [r2], 8           /* 5: pr */
        ;;
        ld8     r24 = [r2], 8           /* 6: ar.fpsr */
        ;;
        ld8     r25 = [r2], 8           /* 7: ar.unat of the caller */
        ;;
        ld8     r26 = [r2], 8           /* 8: ar.bsp */
        ;;
        ld8     r27 = [r2], 8           /* 9: ar.rnat */
        ;;
        ld8     r28 = [r2], 8           /* 10: ar.rsc */
        ;;
        ld8     r29 = [r2], 8           /* 11: ar.unat after the spills */
        ;;
        mov     ar.unat = r29
        ;;
        ld8.fill r4 = [r2], 8           /* 12: r4 to r7 */
        ;;
        ld8.fill r5 = [r2], 8
        ;;
        ld8.fill r6 = [r2], 8
        ;;
        ld8.fill r7 = [r2], 8
        ;;
        ld8     r16 = [r2], 8           /* 16: b1 to b5 */
        ;;
        mov     b1 = r16
        ld8     r16 = [r2], 8
        ;;
        mov     b2 = r16
        ld8     r16 = [r2], 8
        ;;
        mov     b3 = r16
        ld8     r16 = [r2], 8
        ;;
        mov     b4 = r16
        ld8     r16 = [r2], 8
        ;;
        mov     b5 = r16
        ;;
        loadfr  f2
        loadfr  f3
        loadfr  f4
        loadfr  f5
        loadfr  f16
        loadfr  f17
        loadfr  f18
        loadfr  f19
        loadfr  f20
        loadfr  f21
        loadfr  f22
        loadfr  f23
        loadfr  f24
        loadfr  f25
        loadfr  f26
        loadfr  f27
        loadfr  f28
        loadfr  f29
        loadfr  f30
        loadfr  f31
        /*
         * Put the register stack back where it was in setjmp. Write the
         * dirty registers, stop the RSE, drop all stacked registers but
         * the current frame, then move the backing store pointer.
         */
        flushrs
        ;;
        mov     ar.rsc = 0
        ;;
        loadrs
        ;;
        mov     ar.bspstore = r26
        ;;
        mov     ar.rnat = r27
        ;;
        invala
        mov     ar.rsc = r28
        mov     ar.pfs = r21
        mov     b0 = r19
        mov     r12 = r18
        mov     r1 = r20
        mov     ar.lc = r22
        mov     pr = r23, -1
        mov     ar.fpsr = r24
        mov     ar.unat = r25
        ;;
        br.ret.sptk.many b0
        .endp   longjmp#
        .size   longjmp#, . - longjmp#
