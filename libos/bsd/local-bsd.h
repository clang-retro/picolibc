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

#ifndef _LOCAL_BSD_H_
#define _LOCAL_BSD_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/*
 * BSD system calls. Each CPU has its own trap (syscall-<cpu>.S), but on
 * every CPU the kernel takes the call number and up to six arguments,
 * each one machine word, in the order of the C prototype of the call. A
 * 64-bit argument on a 32-bit CPU takes two words, in the byte order of
 * the CPU. On failure, the kernel sets a flag (the carry flag, the
 * summary-overflow bit or a3) and gives the BSD error number.
 *
 * The numbers are the 4.4BSD ones, the same on all CPUs. Where the BSDs
 * went different ways (stat), these are the calls the oldest ELF releases
 * have, which the later ones keep for compatibility.
 *
 * OpenBSD does not keep old calls. It changes some numbers from release
 * to release, so the program asks the kernel for its release at startup
 * (__bsd_start) and the numbers that changed come from __obsd_era.
 * FreeBSD/powerpc changed time_t from 32 to 64 bits in FreeBSD 12, so
 * there the program also asks the kernel for its release.
 */

#if __SIZEOF_LONG__ == 8
#define __BSD_LP64 1
#endif

/* On a 32-bit CPU other than x86 (PowerPC, SPARC, MIPS and m68k), a
 * 64-bit integer is aligned to 8 bytes in a structure, so the kernel's
 * argument list has a word of padding before a 64-bit argument that
 * would start at an odd word. On x86 it is aligned to 4 bytes. */
#if !defined(__BSD_LP64) && !defined(__i386__)
#define __BSD_ALIGN64 1
#endif

/* The 4.4BSD calls, the same on FreeBSD, NetBSD and OpenBSD. */
#define __BSD_SYS_exit   1
#define __BSD_SYS_read   3
#define __BSD_SYS_write  4
#define __BSD_SYS_open   5
#define __BSD_SYS_close  6
#define __BSD_SYS_unlink 10
#define __BSD_SYS_chdir  12
#define __BSD_SYS_break  17
#define __BSD_SYS_getpid 20
#define __BSD_SYS_access 33
#define __BSD_SYS_ioctl  54
#define __BSD_SYS_rename 128
#define __BSD_SYS_mkdir  136
#define __BSD_SYS_rmdir  137

#if defined(__FreeBSD__) || defined(__NetBSD__)
#define __BSD_SYS_kill 37
/* 32-bit time_t (compat_50 on NetBSD 5 and later) */
#define __BSD_SYS_gettimeofday 116
/* lseek(fd, pad, off_t, whence) (freebsd6_lseek on FreeBSD 7 and later) */
#define __BSD_SYS_lseek 199
#endif

#if defined(__FreeBSD__)
/* FreeBSD 3 to 11's stat (freebsd11_stat in 12 and later) */
#define __BSD_SYS_stat  188
#define __BSD_SYS_fstat 189
#define __BSD_SYS_lstat 190
#elif defined(__NetBSD__)
/* NetBSD 1.3 to 2.x's __stat13 (compat_30 in 3.0 and later) */
#define __BSD_SYS_stat  278
#define __BSD_SYS_fstat 279
#define __BSD_SYS_lstat 280
#elif defined(__OpenBSD__)
/*
 * The OpenBSD releases, by the value of kern.osrevision (sysctl
 * {CTL_KERN, KERN_OSREV}, which is the same call, 202, in all of them):
 *
 *   era 0: 3.4 and 3.5     stat 188-190, 32-bit time_t
 *   era 1: 3.6 to 5.4      stat 291-293 (new struct stat), 32-bit time_t
 *   era 2: 5.5 to 5.8      stat 38/53/40 and gettimeofday 67, 64-bit time_t
 *   era 3: 5.9 to 7.0      kill 122
 *   era 4: 7.1 and later   lseek 166, without the pad word
 */
#define __OBSD_SYS_sysctl      202
#define __OBSD_REV_3_6         200411
#define __OBSD_REV_5_5         201405
#define __OBSD_REV_5_9         201605
#define __OBSD_REV_7_1         202204

extern int __obsd_era;
extern int __obsd_rev;

#define __BSD_SYS_kill         (__obsd_era >= 3 ? 122 : 37)
#define __BSD_SYS_gettimeofday (__obsd_era >= 2 ? 67 : 116)
#define __BSD_SYS_lseek        (__obsd_era >= 4 ? 166 : 199)
#define __BSD_SYS_stat         (__obsd_era >= 2 ? 38 : __obsd_era ? 291 : 188)
#define __BSD_SYS_fstat        (__obsd_era >= 2 ? 53 : __obsd_era ? 292 : 189)
#define __BSD_SYS_lstat        (__obsd_era >= 2 ? 40 : __obsd_era ? 293 : 190)

/* Ask the kernel for its release and set __obsd_era. */
void       __obsd_init(void);
#else
#error "Build with --target=<cpu>-unknown-freebsd, <cpu>-unknown-netbsd or <cpu>-unknown-openbsd"
#endif

#if defined(__FreeBSD__)
/* sysctl {CTL_KERN, KERN_OSRELDATE}, the same call in all releases. */
#define __FBSD_SYS_sysctl 202
#define __FBSD_REL_12     1200000

/* The kernel's kern.osreldate, or 0 if it did not give it. */
extern int __fbsd_rel;

/* Ask the kernel for its release and set __fbsd_rel. */
void       __fbsd_init(void);

/* Nonzero if time_t is 64 bits: on all 64-bit CPUs, and on PowerPC from
 * FreeBSD 12. On i386 it is 32 bits in all releases. */
#if defined(__BSD_LP64)
#define __FBSD_TIME64 1
#elif defined(__powerpc__)
#define __FBSD_TIME64 (__fbsd_rel >= __FBSD_REL_12)
#else
#define __FBSD_TIME64 0
#endif
#endif

#if defined(__NetBSD__)
/* Ask the kernel for kern.osrevision and set __nbsd_rev (bsd-unix.c). */
void __nbsd_init(void);
#endif

/* ioctl that tcgetattr makes: TIOCGETA, struct termios. */
#define __BSD_TIOCGETA 0x402c7413

/* Make system call n with up to six arguments and return the result. On
 * failure, set errno and return -1. */
long      __bsd_syscall(long n, long a, long b, long c, long d, long e, long f);

/* The same call, for a call that returns a 64-bit value (lseek): on a
 * 32-bit CPU, the kernel gives it in two registers, which is where a
 * function returns a long long. */
long long __bsd_syscall64(long n, long a, long b, long c, long d, long e, long f);

/* Set errno for a BSD error number and return -1 (in both registers of a
 * long long on a 32-bit CPU). */
long long __bsd_error(long e);

/* Make system call n with up to three arguments. */
#define __bsd_call(n, a, b, c) __bsd_syscall(n, (long)(a), (long)(b), (long)(c), 0, 0, 0)

#endif /* _LOCAL_BSD_H_ */
