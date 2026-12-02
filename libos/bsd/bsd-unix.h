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

#ifndef _BSD_UNIX_H_
#define _BSD_UNIX_H_

/*
 * The UNIX calls of FreeBSD, NetBSD and OpenBSD for the shared UNIX layer
 * (libos/unix). The bsd-*.c files use these names.
 *
 * A BSD kernel sends SIGSYS for a call that it does not have, and the
 * default action of SIGSYS stops the program. Thus the code must not try
 * a call to see if it is there. It selects each call from the release of
 * the kernel: __fbsd_rel (kern.osreldate), __nbsd_rev and __obsd_rev
 * (kern.osrevision). The start code sets these values.
 */

#include "local-bsd.h"
#include "../unix/local-unix.h"
#include <string.h>

/* Eight argument words. Only the calls with a 64-bit argument use more
 * than six words. */
long      __bsd_syscall8(long n, long a, long b, long c, long d, long e, long f, long g, long h);
long long __bsd_syscall8_64(long n, long a, long b, long c, long d, long e, long f, long g,
                            long h) __asm__("__bsd_syscall8");

#define BR(x)                          ((long)(intptr_t)(x))

#define bsd_call0(n)                   __bsd_syscall(n, 0, 0, 0, 0, 0, 0)
#define bsd_call1(n, a)                __bsd_syscall(n, BR(a), 0, 0, 0, 0, 0)
#define bsd_call2(n, a, b)             __bsd_syscall(n, BR(a), BR(b), 0, 0, 0, 0)
#define bsd_call3(n, a, b, c)          __bsd_syscall(n, BR(a), BR(b), BR(c), 0, 0, 0)
#define bsd_call4(n, a, b, c, d)       __bsd_syscall(n, BR(a), BR(b), BR(c), BR(d), 0, 0)
#define bsd_call5(n, a, b, c, d, e)    __bsd_syscall(n, BR(a), BR(b), BR(c), BR(d), BR(e), 0)
#define bsd_call6(n, a, b, c, d, e, f) __bsd_syscall(n, BR(a), BR(b), BR(c), BR(d), BR(e), BR(f))

/* A list of argument words, for a call with a 64-bit argument. */
struct bsd_args {
    long w[8];
    int  n;
};

/* Start an empty list of argument words. */
static inline void
bsd_args_init(struct bsd_args *a)
{
    memset(a, 0, sizeof(*a));
}

/* Add a word to the list. */
static inline void
bsd_arg(struct bsd_args *a, long v)
{
    a->w[a->n++] = v;
}

/* Add a 64-bit value to the list: one word on a 64-bit CPU, and two words
 * in the byte order of the CPU on a 32-bit CPU. On a 32-bit CPU other
 * than x86, the value starts at an even word. */
static inline void
bsd_arg64(struct bsd_args *a, long long v)
{
#ifdef __BSD_LP64
    a->w[a->n++] = (long)v;
#else
#ifdef __BSD_ALIGN64
    if (a->n & 1)
        a->w[a->n++] = 0;
#endif
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    a->w[a->n++] = (long)(v >> 32);
    a->w[a->n++] = (long)(unsigned long)v;
#else
    a->w[a->n++] = (long)(unsigned long)v;
    a->w[a->n++] = (long)(v >> 32);
#endif
#endif
}

/* Make call n with the list of words. */
static inline long
bsd_args_call(long n, const struct bsd_args *a)
{
    return __bsd_syscall8(n, a->w[0], a->w[1], a->w[2], a->w[3], a->w[4], a->w[5], a->w[6],
                          a->w[7]);
}

/* Make call n, which gives two results (fork and the old pipe). Return
 * the first result, and put the second in *r1. */
long __bsd_call2(long n, long a, long *r1);

/* The releases. */
#if defined(__FreeBSD__)
#define FB(rel) (__fbsd_rel >= (rel))
#elif defined(__NetBSD__)
/* The kernel's kern.osrevision (for example 1001000000 for 10.1), or 0 if
 * the kernel did not give it. */
extern int __nbsd_rev;
#define NB(maj, min) (__nbsd_rev >= (maj) * 100000000 + (min) * 1000000)
/* Ask the kernel for its release and set __nbsd_rev. */
void       __nbsd_init(void);
#elif defined(__OpenBSD__)
/* The kernel's kern.osrevision (the year and month of the release, for
 * example 202204 for 7.1). */
extern int __obsd_rev;
#define OB(rev) (__obsd_rev >= (rev))
#endif

/* Nonzero if the kernel's time_t is 64 bits for the calls that this
 * layer makes. NetBSD keeps the calls with a long time_t (COMPAT_50). */
#if defined(__FreeBSD__)
#define BSD_TIME64 (__FBSD_TIME64)
#elif defined(__OpenBSD__) && !defined(__BSD_LP64)
#define BSD_TIME64 (__obsd_era >= 2)
#elif defined(__BSD_LP64)
#define BSD_TIME64 1
#else
#define BSD_TIME64 0
#endif

/* The kernel's struct timespec and struct timeval, with a 64-bit or a
 * long time_t. A buffer holds the larger form. */
struct bsd_time64 {
    int64_t sec;
    long    frac;
};
struct bsd_time32 {
    long sec;
    long frac;
};
union bsd_time {
    struct bsd_time64 t64;
    struct bsd_time32 t32;
};

/* Put a time (seconds and a fraction) in the kernel form. */
static inline void
bsd_time_put(union bsd_time *k, int64_t sec, long frac)
{
    if (BSD_TIME64) {
        k->t64.sec = sec;
        k->t64.frac = frac;
    } else {
        k->t32.sec = (long)sec;
        k->t32.frac = frac;
    }
}

/* Get the seconds of a time in the kernel form. */
static inline int64_t
bsd_time_sec(const union bsd_time *k)
{
    return BSD_TIME64 ? k->t64.sec : (int64_t)k->t32.sec;
}

/* Get the fraction of a time in the kernel form. */
static inline long
bsd_time_frac(const union bsd_time *k)
{
    return BSD_TIME64 ? k->t64.frac : k->t32.frac;
}

/* The kernel signal set: 128 signals in four words (FreeBSD and NetBSD),
 * or 32 signals in one word (OpenBSD). */
typedef struct {
    uint32_t bits[4];
} bsd_sigset_t;

/* Change between picolibc's and the kernel's signal sets. */
void __bsd_set_to_kernel(bsd_sigset_t *k, const sigset_t *s);
void __bsd_set_from_kernel(sigset_t *s, const bsd_sigset_t *k);

/* Change between picolibc's and the kernel's open flags. */
long __bsd_oflags_to_kernel(int flags);
int  __bsd_oflags_from_kernel(long k);

/* sysctl with a name of n numbers. */
int  __bsd_sysctl(const int *name, unsigned n, void *old, size_t *oldlen, const void *new,
                  size_t newlen);

/* The CTL_KERN and CTL_HW numbers that this layer uses. */
#define BSD_CTL_KERN       1
#define BSD_CTL_HW         6
#define BSD_KERN_OSTYPE    1
#define BSD_KERN_OSRELEASE 2
#define BSD_KERN_OSREV     3
#define BSD_KERN_VERSION   4
#define BSD_KERN_HOSTNAME  10
#define BSD_KERN_HOSTID    11
#define BSD_KERN_CLOCKRATE 12
#define BSD_HW_MACHINE     1

#endif /* _BSD_UNIX_H_ */
