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
 * OS-9/68K (and CD-RTOS, the OS-9 of the Philips CD-i) system calls for
 * the picolibc OS-9 layer. A program makes a system call with "trap #0"
 * and the function code in the word after it. The registers hold the
 * arguments and the results; the kernel keeps the other registers. On an
 * error, the carry flag is set and d1.w holds the error code.
 *
 * The values here come from the OS-9 Technical Manual (version 2.4).
 */

#ifndef _LOCAL_OS9_H_
#define _LOCAL_OS9_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/* Service request codes. */
#define F_Link   0x00
#define F_Exit   0x06
#define F_Send   0x08
#define F_Icpt   0x09
#define F_Sleep  0x0A
#define F_ID     0x0C
#define F_Time   0x15
#define F_Julian 0x20
#define F_SRqMem 0x28
#define F_SRtMem 0x29
#define F_RTE    0x1E
#define I_Dup    0x82
#define I_Create 0x83
#define I_Open   0x84
#define I_MakDir 0x85
#define I_ChgDir 0x86
#define I_Delete 0x87
#define I_Seek   0x88
#define I_Read   0x89
#define I_Write  0x8A
#define I_ReadLn 0x8B
#define I_WritLn 0x8C
#define I_GetStt 0x8D
#define I_SetStt 0x8E
#define I_Close  0x8F

/* I$GetStt and I$SetStt function codes. */
#define SS_Opt  0x00 /* path options (128 bytes) */
#define SS_Size 0x02 /* file size, in d2.l */
#define SS_Pos  0x05 /* file position, in d2.l */
#define SS_EOF  0x06 /* end of file test */
#define SS_FD   0x0F /* file descriptor sector */

/* Access mode bits of I$Open, I$Create, I$Delete and I$ChgDir. */
#define OS9_READ    0x01
#define OS9_WRITE   0x02
#define OS9_EXEC    0x04
#define OS9_SIZE    0x20 /* I$Create: d2.l is the initial size */
#define OS9_NOSHARE 0x40
#define OS9_DIR     0x80

/* File attribute bits of I$Create and I$MakDir. */
#define OS9_ATTR_OREAD   0x01
#define OS9_ATTR_OWRITE  0x02
#define OS9_ATTR_OEXEC   0x04
#define OS9_ATTR_PREAD   0x08
#define OS9_ATTR_PWRITE  0x10
#define OS9_ATTR_PEXEC   0x20
#define OS9_ATTR_NOSHARE 0x40
#define OS9_ATTR_DIR     0x80

/* Device types: the first byte of the path options (PD_DTP). */
#define OS9_DT_SCF 0 /* sequential character devices: terminals */
#define OS9_DT_RBF 1 /* random block devices: disks */

/* Error codes. */
#define E_BPNUM  201
#define E_BMODE  203
#define E_MEMFUL 207
#define E_UNKSVC 208
#define E_EOF    211
#define E_FNA    214
#define E_BPNAM  215
#define E_PNNF   216
#define E_CEF    218
#define E_IPRCID 224
#define E_PARAM  225
#define E_NORAM  237
#define E_DNE    238
#define E_WP     242
#define E_FULL   248
#define E_DEVBSY 250
#define E_SHARE  253

/* The registers of a system call: the arguments in, the results out. */
struct __os9_regs {
    unsigned long d0, d1, d2, d3;
    void         *a0, *a1, *a2;
};

#define __OS9_STR(x)  #x
#define __OS9_XSTR(x) __OS9_STR(x)

/*
 * Makes the system call CODE (a number) with the registers in R. Returns 0
 * or the OS-9 error code. The kernel keeps a3 to a6 and d4 to d7.
 */
#define __OS9_CALL(CODE, R)                                                                        \
    ({                                                                                             \
        register unsigned long __d0 __asm__("d0") = (R).d0;                                        \
        register unsigned long __d1 __asm__("d1") = (R).d1;                                        \
        register unsigned long __d2 __asm__("d2") = (R).d2;                                        \
        register unsigned long __d3 __asm__("d3") = (R).d3;                                        \
        register void         *__a0 __asm__("a0") = (R).a0;                                        \
        register void         *__a1 __asm__("a1") = (R).a1;                                        \
        register void         *__a2 __asm__("a2") = (R).a2;                                        \
        unsigned char          __cs;                                                               \
        __asm__ volatile("trap #0\n\t.short " __OS9_XSTR(CODE) "\n\tscs %7"                        \
                         : "+r"(__d0), "+r"(__d1), "+r"(__d2), "+r"(__d3), "+r"(__a0), "+r"(__a1), \
                           "+r"(__a2), "=d"(__cs)                                                  \
                         :                                                                         \
                         : "cc", "memory");                                                        \
        (R).d0 = __d0;                                                                             \
        (R).d1 = __d1;                                                                             \
        (R).d2 = __d2;                                                                             \
        (R).d3 = __d3;                                                                             \
        (R).a0 = __a0;                                                                             \
        (R).a1 = __a1;                                                                             \
        (R).a2 = __a2;                                                                             \
        __cs ? (int)(unsigned short)__d1 : 0;                                                      \
    })

/* The startup values that crt0.S saves. */
extern char         *__os9_module;     /* the program module (a3) */
extern char         *__os9_params;     /* the parameter string (a5) */
extern unsigned long __os9_param_size; /* its size (d5) */

/* Sets errno from an OS-9 error code and returns -1. */
int                  __os9_error(int code);

/* Path flags that the layer keeps, by path number. */
#define __OS9_MAX_PATHS 32
#define __OS9_FD_TTY    0x01 /* an SCF device: \n is written as \r */
#define __OS9_FD_APPEND 0x02 /* O_APPEND */
#define __OS9_FD_KNOWN  0x04 /* the device type is known */
extern unsigned char __os9_fd_flags[__OS9_MAX_PATHS];

/* Returns the flags of path fd, testing the device type the first time. */
int                  __os9_fd(int fd);

/* Returns the size of open path fd, or -1 with errno set. */
off_t                __os9_file_size(int fd);

#endif /* _LOCAL_OS9_H_ */
