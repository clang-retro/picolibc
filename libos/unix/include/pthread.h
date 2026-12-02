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

#ifndef _PTHREAD_H_
#define _PTHREAD_H_

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sched.h>
#include <time.h>

_BEGIN_STD_C

/*
 * POSIX threads for the IRIX, Solaris and BSD libraries. The threads are
 * user-level threads in one process. A thread runs until it blocks in a
 * pthread function, sleeps or calls sched_yield. Refer to
 * libos/unix/README.md.
 */

struct __pthread;

typedef struct __pthread *pthread_t;

typedef struct {
    int                __detachstate;
    int                __inheritsched;
    int                __schedpolicy;
    int                __scope;
    struct sched_param __schedparam;
    size_t             __stacksize;
    size_t             __guardsize;
    void              *__stackaddr;
} pthread_attr_t;

typedef struct {
    int __type;
    int __pshared;
    int __protocol;
    int __prioceiling;
} pthread_mutexattr_t;

typedef struct {
    struct __pthread *__owner;
    struct __pthread *__waiters;
    int               __count;
    int               __type;
    int               __prioceiling;
} pthread_mutex_t;

typedef struct {
    int __pshared;
} pthread_condattr_t;

typedef struct {
    struct __pthread *__waiters;
} pthread_cond_t;

typedef struct {
    int __pshared;
} pthread_rwlockattr_t;

typedef struct {
    struct __pthread *__writer;
    struct __pthread *__waiters;
    int               __readers;
} pthread_rwlock_t;

typedef unsigned int pthread_key_t;

typedef struct {
    int __state;
} pthread_once_t;

/* The cleanup handlers of a thread, from pthread_cleanup_push. */
struct __pthread_cleanup {
    struct __pthread_cleanup *__next;
    void                      (*__routine)(void *);
    void                     *__arg;
};

#define PTHREAD_CREATE_JOINABLE     0
#define PTHREAD_CREATE_DETACHED     1

#define PTHREAD_INHERIT_SCHED       0
#define PTHREAD_EXPLICIT_SCHED      1

#define PTHREAD_SCOPE_PROCESS       0
#define PTHREAD_SCOPE_SYSTEM        1

#define PTHREAD_PROCESS_PRIVATE     0
#define PTHREAD_PROCESS_SHARED      1

#define PTHREAD_MUTEX_NORMAL        0
#define PTHREAD_MUTEX_ERRORCHECK    1
#define PTHREAD_MUTEX_RECURSIVE     2
#define PTHREAD_MUTEX_DEFAULT       PTHREAD_MUTEX_NORMAL

#define PTHREAD_PRIO_NONE           0
#define PTHREAD_PRIO_INHERIT        1
#define PTHREAD_PRIO_PROTECT        2

#define PTHREAD_CANCEL_ENABLE       0
#define PTHREAD_CANCEL_DISABLE      1

#define PTHREAD_CANCEL_DEFERRED     0
#define PTHREAD_CANCEL_ASYNCHRONOUS 1

#define PTHREAD_CANCELED            ((void *)-1)

#define PTHREAD_MUTEX_INITIALIZER   { 0, 0, 0, PTHREAD_MUTEX_DEFAULT, 0 }
#define PTHREAD_COND_INITIALIZER    { 0 }
#define PTHREAD_RWLOCK_INITIALIZER  { 0, 0, 0 }
#define PTHREAD_ONCE_INIT           { 0 }

int  pthread_atfork(void (*)(void), void (*)(void), void (*)(void));
int  pthread_attr_destroy(pthread_attr_t *);
int  pthread_attr_getdetachstate(const pthread_attr_t *, int *);
int  pthread_attr_getguardsize(const pthread_attr_t  *__restrict, size_t  *__restrict);
int  pthread_attr_getinheritsched(const pthread_attr_t  *__restrict, int  *__restrict);
int  pthread_attr_getschedparam(const pthread_attr_t  *__restrict, struct sched_param  *__restrict);
int  pthread_attr_getschedpolicy(const pthread_attr_t  *__restrict, int  *__restrict);
int  pthread_attr_getscope(const pthread_attr_t  *__restrict, int  *__restrict);
int  pthread_attr_getstack(const pthread_attr_t  *__restrict, void  **__restrict,
                           size_t  *__restrict);
int  pthread_attr_getstackaddr(const pthread_attr_t  *__restrict, void  **__restrict);
int  pthread_attr_getstacksize(const pthread_attr_t  *__restrict, size_t  *__restrict);
int  pthread_attr_init(pthread_attr_t *);
int  pthread_attr_setdetachstate(pthread_attr_t *, int);
int  pthread_attr_setguardsize(pthread_attr_t *, size_t);
int  pthread_attr_setinheritsched(pthread_attr_t *, int);
int  pthread_attr_setschedparam(pthread_attr_t  *__restrict, const struct sched_param  *__restrict);
int  pthread_attr_setschedpolicy(pthread_attr_t *, int);
int  pthread_attr_setscope(pthread_attr_t *, int);
int  pthread_attr_setstack(pthread_attr_t *, void *, size_t);
int  pthread_attr_setstackaddr(pthread_attr_t *, void *);
int  pthread_attr_setstacksize(pthread_attr_t *, size_t);
int  pthread_cancel(pthread_t);
void __pthread_cleanup_push(struct __pthread_cleanup *, void (*)(void *), void *);
void __pthread_cleanup_pop(struct __pthread_cleanup *, int);
int  pthread_cond_broadcast(pthread_cond_t *);
int  pthread_cond_destroy(pthread_cond_t *);
int  pthread_cond_init(pthread_cond_t  *__restrict, const pthread_condattr_t  *__restrict);
int  pthread_cond_signal(pthread_cond_t *);
int  pthread_cond_timedwait(pthread_cond_t  *__restrict, pthread_mutex_t  *__restrict,
                            const struct timespec  *__restrict);
int  pthread_cond_wait(pthread_cond_t  *__restrict, pthread_mutex_t  *__restrict);
int  pthread_condattr_destroy(pthread_condattr_t *);
int  pthread_condattr_getpshared(const pthread_condattr_t  *__restrict, int  *__restrict);
int  pthread_condattr_init(pthread_condattr_t *);
int  pthread_condattr_setpshared(pthread_condattr_t *, int);
int  pthread_create(pthread_t  *__restrict, const pthread_attr_t  *__restrict, void *(*)(void *),
                    void  *__restrict);
int  pthread_detach(pthread_t);
int  pthread_equal(pthread_t, pthread_t);
__noreturn void pthread_exit(void *);
int             pthread_getconcurrency(void);
int             pthread_getschedparam(pthread_t, int             *__restrict, struct sched_param             *__restrict);
void           *pthread_getspecific(pthread_key_t);
int             pthread_join(pthread_t, void **);
int             pthread_key_create(pthread_key_t *, void (*)(void *));
int             pthread_key_delete(pthread_key_t);
int             pthread_mutex_destroy(pthread_mutex_t *);
int             pthread_mutex_getprioceiling(const pthread_mutex_t             *__restrict, int             *__restrict);
int pthread_mutex_init(pthread_mutex_t * __restrict, const pthread_mutexattr_t * __restrict);
int pthread_mutex_lock(pthread_mutex_t *);
int pthread_mutex_setprioceiling(pthread_mutex_t * __restrict, int, int * __restrict);
int pthread_mutex_timedlock(pthread_mutex_t * __restrict, const struct timespec * __restrict);
int pthread_mutex_trylock(pthread_mutex_t *);
int pthread_mutex_unlock(pthread_mutex_t *);
int pthread_mutexattr_destroy(pthread_mutexattr_t *);
int pthread_mutexattr_getprioceiling(const pthread_mutexattr_t * __restrict, int * __restrict);
int pthread_mutexattr_getprotocol(const pthread_mutexattr_t * __restrict, int * __restrict);
int pthread_mutexattr_getpshared(const pthread_mutexattr_t * __restrict, int * __restrict);
int pthread_mutexattr_gettype(const pthread_mutexattr_t * __restrict, int * __restrict);
int pthread_mutexattr_init(pthread_mutexattr_t *);
int pthread_mutexattr_setprioceiling(pthread_mutexattr_t *, int);
int pthread_mutexattr_setprotocol(pthread_mutexattr_t *, int);
int pthread_mutexattr_setpshared(pthread_mutexattr_t *, int);
int pthread_mutexattr_settype(pthread_mutexattr_t *, int);
int pthread_once(pthread_once_t *, void (*)(void));
int pthread_rwlock_destroy(pthread_rwlock_t *);
int pthread_rwlock_init(pthread_rwlock_t * __restrict, const pthread_rwlockattr_t * __restrict);
int pthread_rwlock_rdlock(pthread_rwlock_t *);
int pthread_rwlock_tryrdlock(pthread_rwlock_t *);
int pthread_rwlock_trywrlock(pthread_rwlock_t *);
int pthread_rwlock_unlock(pthread_rwlock_t *);
int pthread_rwlock_wrlock(pthread_rwlock_t *);
int pthread_rwlockattr_destroy(pthread_rwlockattr_t *);
int pthread_rwlockattr_getpshared(const pthread_rwlockattr_t * __restrict, int * __restrict);
int pthread_rwlockattr_init(pthread_rwlockattr_t *);
int pthread_rwlockattr_setpshared(pthread_rwlockattr_t *, int);
pthread_t pthread_self(void);
int       pthread_setcancelstate(int, int *);
int       pthread_setcanceltype(int, int *);
int       pthread_setconcurrency(int);
int       pthread_setschedparam(pthread_t, int, const struct sched_param *);
int       pthread_setspecific(pthread_key_t, const void *);
void      pthread_testcancel(void);

/*
 * pthread_cleanup_push and pthread_cleanup_pop are macros: each push
 * opens a block, and the pop in the same function closes it.
 */
#define pthread_cleanup_push(routine, arg)                                \
    {                                                                     \
        struct __pthread_cleanup __pthread_cleanup_buf;                   \
        __pthread_cleanup_push(&__pthread_cleanup_buf, (routine), (arg));

#define pthread_cleanup_pop(execute)                          \
    __pthread_cleanup_pop(&__pthread_cleanup_buf, (execute)); \
    }

_END_STD_C

#endif /* _PTHREAD_H_ */
