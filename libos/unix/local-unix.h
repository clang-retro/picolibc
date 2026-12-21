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

#ifndef _LOCAL_UNIX_H_
#define _LOCAL_UNIX_H_

#define _GNU_SOURCE
#define _DEFAULT_SOURCE

#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>
#include <ucontext.h>

/*
 * The shared POSIX layer of the IRIX, Solaris and BSD libraries. The
 * functions here are internal to the C library.
 */

/* context.S: save and load the registers of a context. */
int             __unix_ctx_save(mcontext_t *m) __returns_twice;
__noreturn void __unix_ctx_load(const mcontext_t *m, int val);
void            __unix_ctx_start(void);

/* ucontext.c: the C code of a new context from makecontext. */
__noreturn void __unix_ctx_main(ucontext_t *ucp);

/*
 * Each system layer supplies these.
 */

/* Suspend the process (not the thread) for the time in req. */
int             __unix_nanosleep(const struct timespec *req, struct timespec *rem);

/* Make a new process. Returns as fork does. */
pid_t           __unix_fork(void);

/* __unix_getdents and __unix_dirent. */
#include "unix-dirent.h"

/* Get memory for the stack of a thread, and give it back. The system
 * layer can use mmap (OpenBSD needs MAP_STACK) or malloc. */
void      *__unix_stack_alloc(size_t size);
void       __unix_stack_free(void *stack, size_t size);

/* On CPUs whose context has the thread pointer (CTX_TP in context.h),
 * each thread gets its own TLS block. __unix_tls_new makes one from the
 * TLS segment of the program. It returns the thread pointer, and in *mem
 * the memory to give to free. It returns NULL if the program has no TLS
 * segment or if there is no memory. __unix_tls_size gives the size of the
 * TLS segment (0 if there is none). */
void      *__unix_tls_new(void **mem);
size_t     __unix_tls_size(void);

/*
 * pthread.c: the scheduler of the user-level threads.
 */

/* Nonzero when the program made a thread with pthread_create. */
extern int __pt_active;

/* Let another thread run, if one can. */
void       __pt_yield(void);

/* Suspend the calling thread until the time in abstime (CLOCK_REALTIME).
 * The other threads run. Returns 0, or EINTR if pthread_cancel woke it. */
int        __pt_sleep_until(const struct timespec *abstime);

/* Block the calling thread on the wait queue *q until __pt_wake_first
 * wakes it, or until abstime if it is not NULL. A cancellation point.
 * Returns 0, or ETIMEDOUT. */
struct __pthread;
int  __pt_block_queue(struct __pthread **q, const struct timespec *abstime);

/* Wake the first thread on the wait queue *q. Returns 1, or 0 if the
 * queue is empty. */
int  __pt_wake_first(struct __pthread **q);

/* Act on a pending cancel request, at a cancellation point. */
void __pt_testcancel(void);

/* The fork handlers of pthread_atfork, and the reset of the thread list in
 * the child. */
void __pt_fork_prepare(void);
void __pt_fork_parent(void);
void __pt_fork_child(void);

/* The current time of CLOCK_REALTIME. */
/* Make the file name of a named IPC object (kind is "sem", "mq" or
 * "shm"): /tmp/.<kind>.<name>. */
int  __unix_ipc_path(const char *kind, const char *name, char *buf, size_t size);

void __unix_now(struct timespec *ts);

/* Add a relative time to the current time. */
void __unix_deadline(struct timespec *abs, const struct timespec *rel);

/* Compare two times: <0, 0 or >0. */
int  __unix_timecmp(const struct timespec *a, const struct timespec *b);

#endif /* _LOCAL_UNIX_H_ */
