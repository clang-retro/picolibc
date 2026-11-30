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
 * System calls for IBM AIX PS/2 (1.1 to 1.3) on 32-bit x86. The kernel (a
 * System V Release 3 one from Locus, with BSD additions) takes them
 * through the lcall $7,$0 gate, as SCO's do, with the System V numbers
 * for the old calls and its own for the newer ones (rename,
 * gettimeofday, statx). These come from AIX PS/2's libc.
 */

#ifndef _LOCAL_AIXPS2_H_
#define _LOCAL_AIXPS2_H_

#define _GNU_SOURCE
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define __AIXPS2_SYS_exit         1
#define __AIXPS2_SYS_read         3
#define __AIXPS2_SYS_write        4
#define __AIXPS2_SYS_open         5
#define __AIXPS2_SYS_close        6
#define __AIXPS2_SYS_unlink       10
#define __AIXPS2_SYS_chdir        12
#define __AIXPS2_SYS_brk          17
#define __AIXPS2_SYS_lseek        19
#define __AIXPS2_SYS_getpid       20
#define __AIXPS2_SYS_access       33
#define __AIXPS2_SYS_kill         37
#define __AIXPS2_SYS_ioctl        54
#define __AIXPS2_SYS_rmdir        79
#define __AIXPS2_SYS_mkdir        80
#define __AIXPS2_SYS_gettimeofday 182
#define __AIXPS2_SYS_rename       222
#define __AIXPS2_SYS_statx        248
#define __AIXPS2_SYS_fstatx       249

/* ioctl: TCGETA, ('T' << 8) | 1, with a struct termio (18 bytes). */
#define __AIXPS2_TCGETA 0x5401

long __aixps2_syscall(long n, long a, long b, long c, long d);
long __aixps2_error(long e);

#define __aixps2_call(n, a, b, c) __aixps2_syscall(n, (long)(a), (long)(b), (long)(c), 0)
#define __aixps2_call4(n, a, b, c, d)                               \
    __aixps2_syscall(n, (long)(a), (long)(b), (long)(c), (long)(d))

#endif /* _LOCAL_AIXPS2_H_ */
