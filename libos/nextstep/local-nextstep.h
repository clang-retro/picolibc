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

#ifndef _LOCAL_NEXTSTEP_H_
#define _LOCAL_NEXTSTEP_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/*
 * NeXTSTEP and OPENSTEP system calls. The kernel is Mach 2.5 with a 4.3BSD
 * layer, and the BSD calls keep their 4.3BSD numbers. On the 68k a call
 * takes its number in d0 and its arguments in d1 to d6, and traps with
 * "trap #4". On the i386 it takes its number in eax and its arguments on
 * the stack above a return address, and calls "lcall $0x2b,$0". The
 * result is in d0 or eax; on failure the kernel sets the carry flag and
 * puts the 4.3BSD error number there. (These are the stubs of NeXT's own
 * libsys in NEXTSTEP 3.3.)
 *
 * NeXT's own libraries are not used: these numbers and layouts are those
 * of 4.3BSD, which NeXT kept and Darwin keeps as its "old" calls.
 */
#define __NX_SYS_exit         1
#define __NX_SYS_read         3
#define __NX_SYS_write        4
#define __NX_SYS_open         5
#define __NX_SYS_close        6
#define __NX_SYS_unlink       10
#define __NX_SYS_chdir        12
#define __NX_SYS_lseek        19 /* 32-bit off_t */
#define __NX_SYS_getpid       20
#define __NX_SYS_access       33
#define __NX_SYS_kill         37
#define __NX_SYS_stat         38 /* the 4.3BSD struct stat */
#define __NX_SYS_lstat        40
#define __NX_SYS_ioctl        54
#define __NX_SYS_fstat        62
#define __NX_SYS_gettimeofday 116
#define __NX_SYS_rename       128
#define __NX_SYS_mkdir        136
#define __NX_SYS_rmdir        137

/* The ioctl that isatty makes: the 4.3BSD TIOCGETP, struct sgttyb (6
 * bytes). */
#define __NX_TIOCGETP 0x40067408

/* Make system call n with up to six arguments. On failure, sets errno and
 * returns -1. */
long __nextstep_syscall(long n, long a, long b, long c, long d, long e, long f);

/* Set errno for a NeXTSTEP error number; returns -1. */
long __nextstep_error(long e);

#define __nx_call(n, a, b, c) \
    __nextstep_syscall(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)

#endif /* _LOCAL_NEXTSTEP_H_ */
