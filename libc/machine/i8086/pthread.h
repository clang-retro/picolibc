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
 * pthread.h - POSIX threads for DOS programs (i8086-pc-msdos and
 * i386-pc-msdos) and 16-bit OS/2 programs (i8086-pc-os2).
 *
 * DOS has no threads, so the library switches the threads itself. The
 * threads are cooperative: a thread runs until it calls a function that
 * waits (pthread_join, pthread_mutex_lock on a locked mutex,
 * pthread_cond_wait, sched_yield, sleep, usleep or nanosleep). Then the
 * next thread runs. A thread that does not wait stops all other threads.
 *
 * All threads have the same priority, so the scheduling attributes and
 * the priority ceilings are kept but have no effect. Cancellation is
 * deferred to the cancellation points; with PTHREAD_CANCEL_ASYNCHRONOUS
 * it occurs at the next thread switch.
 */

#ifndef _PTHREAD_H
#define _PTHREAD_H

#include <sched.h>
#include <stddef.h>
#include <sys/types.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __msdos_thread *pthread_t;

typedef struct {
    int                __detach;    /* PTHREAD_CREATE_JOINABLE or PTHREAD_CREATE_DETACHED */
    size_t             __stacksize; /* 0: the default, 64 KiB (16-bit DOS: 8 KiB) */
    void              *__stacktop;  /* the top of a stack from the program, or NULL */
    size_t             __guardsize; /* kept only: DOS has no guard pages */
    int                __scope;     /* a PTHREAD_SCOPE_ value */
    int                __inherit;   /* a PTHREAD_ value for the scheduling attributes */
    int                __policy;    /* a SCHED_ value */
    struct sched_param __param;
} pthread_attr_t;

#define PTHREAD_CREATE_JOINABLE     0
#define PTHREAD_CREATE_DETACHED     1

#define PTHREAD_SCOPE_SYSTEM        0
#define PTHREAD_SCOPE_PROCESS       1

#define PTHREAD_INHERIT_SCHED       0
#define PTHREAD_EXPLICIT_SCHED      1

#define PTHREAD_PROCESS_PRIVATE     0
#define PTHREAD_PROCESS_SHARED      1

#define PTHREAD_PRIO_NONE           0
#define PTHREAD_PRIO_INHERIT        1
#define PTHREAD_PRIO_PROTECT        2

#define PTHREAD_CANCEL_ENABLE       0
#define PTHREAD_CANCEL_DISABLE      1
#define PTHREAD_CANCEL_DEFERRED     0
#define PTHREAD_CANCEL_ASYNCHRONOUS 1
#define PTHREAD_CANCELED            ((void *)-1)

/* The smallest stack that pthread_attr_setstacksize accepts. */
#ifdef __DPMI__
#define PTHREAD_STACK_MIN 4096
#else
#define PTHREAD_STACK_MIN 1024
#endif

typedef struct {
    int       __type;        /* a PTHREAD_MUTEX_ value */
    unsigned  __count;       /* how many times the owner locked it */
    pthread_t __owner;       /* NULL when not locked */
    int       __prioceiling; /* kept only: all threads have the same priority */
} pthread_mutex_t;

typedef struct {
    int __type;
    int __protocol; /* a PTHREAD_PRIO_ value */
    int __prioceiling;
    int __pshared; /* a PTHREAD_PROCESS_ value */
} pthread_mutexattr_t;

#define PTHREAD_MUTEX_NORMAL                   0
#define PTHREAD_MUTEX_RECURSIVE                1
#define PTHREAD_MUTEX_ERRORCHECK               2
#define PTHREAD_MUTEX_DEFAULT                  PTHREAD_MUTEX_NORMAL

#define PTHREAD_MUTEX_INITIALIZER              { PTHREAD_MUTEX_NORMAL, 0, 0, 0 }
#define PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP { PTHREAD_MUTEX_RECURSIVE, 0, 0, 0 }

typedef struct {
    unsigned long __seq; /* changes at each signal or broadcast */
} pthread_cond_t;

typedef struct {
    int __pshared; /* a PTHREAD_PROCESS_ value */
} pthread_condattr_t;

#define PTHREAD_COND_INITIALIZER { 0 }

/* A read-write lock. Readers have priority: a thread can get a read lock
   again while it has one, also when a writer waits. */
typedef struct {
    unsigned  __readers; /* how many read locks the threads have */
    pthread_t __writer;  /* the thread that has the write lock, or NULL */
} pthread_rwlock_t;

typedef struct {
    int __pshared; /* a PTHREAD_PROCESS_ value */
} pthread_rwlockattr_t;

#define PTHREAD_RWLOCK_INITIALIZER { 0, 0 }

typedef unsigned pthread_key_t;

#define PTHREAD_KEYS_MAX              64
#define PTHREAD_DESTRUCTOR_ITERATIONS 4

typedef struct {
    int __done; /* 0: not run, 1: running, 2: done */
} pthread_once_t;

#define PTHREAD_ONCE_INIT { 0 }

/* One record of pthread_cleanup_push, on the stack of the thread. */
struct __pthread_cleanup {
    void                      (*__fn)(void *);
    void                     *__arg;
    struct __pthread_cleanup *__prev;
};

void __pthread_cleanup_push(struct __pthread_cleanup *__c, void (*__fn)(void *), void *__arg);
void __pthread_cleanup_pop(struct __pthread_cleanup *__c, int __execute);

/* pthread_cleanup_push and pthread_cleanup_pop must be a pair in the same
   block, as POSIX tells. */
#define pthread_cleanup_push(fn, arg)                                \
    {                                                                \
        struct __pthread_cleanup __pthread_cleanup_rec;              \
        __pthread_cleanup_push(&__pthread_cleanup_rec, (fn), (arg));
#define pthread_cleanup_pop(execute)                          \
    __pthread_cleanup_pop(&__pthread_cleanup_rec, (execute)); \
    }

int       pthread_attr_init(pthread_attr_t *attr);
int       pthread_attr_destroy(pthread_attr_t *attr);
int       pthread_attr_setdetachstate(pthread_attr_t *attr, int state);
int       pthread_attr_getdetachstate(const pthread_attr_t *attr, int *state);
int       pthread_attr_setstacksize(pthread_attr_t *attr, size_t size);
int       pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *size);
int       pthread_attr_setstackaddr(pthread_attr_t *attr, void *addr);
int       pthread_attr_getstackaddr(const pthread_attr_t *attr, void **addr);
int       pthread_attr_setstack(pthread_attr_t *attr, void *addr, size_t size);
int       pthread_attr_getstack(const pthread_attr_t *attr, void **addr, size_t *size);
int       pthread_attr_setguardsize(pthread_attr_t *attr, size_t size);
int       pthread_attr_getguardsize(const pthread_attr_t *attr, size_t *size);
int       pthread_attr_setscope(pthread_attr_t *attr, int scope);
int       pthread_attr_getscope(const pthread_attr_t *attr, int *scope);
int       pthread_attr_setinheritsched(pthread_attr_t *attr, int inherit);
int       pthread_attr_getinheritsched(const pthread_attr_t *attr, int *inherit);
int       pthread_attr_setschedpolicy(pthread_attr_t *attr, int policy);
int       pthread_attr_getschedpolicy(const pthread_attr_t *attr, int *policy);
int       pthread_attr_setschedparam(pthread_attr_t *attr, const struct sched_param *param);
int       pthread_attr_getschedparam(const pthread_attr_t *attr, struct sched_param *param);

int       pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *),
                         void *arg);
int       pthread_join(pthread_t thread, void **result);
int       pthread_detach(pthread_t thread);
void      pthread_exit(void *result) __attribute__((__noreturn__));
pthread_t pthread_self(void);
int       pthread_equal(pthread_t a, pthread_t b);
int       pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void));

int       pthread_cancel(pthread_t thread);
int       pthread_setcancelstate(int state, int *oldstate);
int       pthread_setcanceltype(int type, int *oldtype);
void      pthread_testcancel(void);

int       pthread_getschedparam(pthread_t thread, int *policy, struct sched_param *param);
int       pthread_setschedparam(pthread_t thread, int policy, const struct sched_param *param);
int       pthread_getconcurrency(void);
int       pthread_setconcurrency(int level);

int       pthread_mutexattr_init(pthread_mutexattr_t *attr);
int       pthread_mutexattr_destroy(pthread_mutexattr_t *attr);
int       pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type);
int       pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *type);
int       pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol);
int       pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol);
int       pthread_mutexattr_setprioceiling(pthread_mutexattr_t *attr, int prioceiling);
int       pthread_mutexattr_getprioceiling(const pthread_mutexattr_t *attr, int *prioceiling);
int       pthread_mutexattr_setpshared(pthread_mutexattr_t *attr, int pshared);
int       pthread_mutexattr_getpshared(const pthread_mutexattr_t *attr, int *pshared);
int       pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr);
int       pthread_mutex_destroy(pthread_mutex_t *mutex);
int       pthread_mutex_lock(pthread_mutex_t *mutex);
int       pthread_mutex_trylock(pthread_mutex_t *mutex);
int       pthread_mutex_timedlock(pthread_mutex_t *mutex, const struct timespec *abstime);
int       pthread_mutex_unlock(pthread_mutex_t *mutex);
int       pthread_mutex_setprioceiling(pthread_mutex_t *mutex, int prioceiling, int *old);
int       pthread_mutex_getprioceiling(const pthread_mutex_t *mutex, int *prioceiling);

int       pthread_condattr_init(pthread_condattr_t *attr);
int       pthread_condattr_destroy(pthread_condattr_t *attr);
int       pthread_condattr_setpshared(pthread_condattr_t *attr, int pshared);
int       pthread_condattr_getpshared(const pthread_condattr_t *attr, int *pshared);
int       pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr);
int       pthread_cond_destroy(pthread_cond_t *cond);
int       pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex);
int       pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                                 const struct timespec *abstime);
int       pthread_cond_signal(pthread_cond_t *cond);
int       pthread_cond_broadcast(pthread_cond_t *cond);

int       pthread_rwlockattr_init(pthread_rwlockattr_t *attr);
int       pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr);
int       pthread_rwlockattr_setpshared(pthread_rwlockattr_t *attr, int pshared);
int       pthread_rwlockattr_getpshared(const pthread_rwlockattr_t *attr, int *pshared);
int       pthread_rwlock_init(pthread_rwlock_t *rwlock, const pthread_rwlockattr_t *attr);
int       pthread_rwlock_destroy(pthread_rwlock_t *rwlock);
int       pthread_rwlock_rdlock(pthread_rwlock_t *rwlock);
int       pthread_rwlock_tryrdlock(pthread_rwlock_t *rwlock);
int       pthread_rwlock_timedrdlock(pthread_rwlock_t *rwlock, const struct timespec *abstime);
int       pthread_rwlock_wrlock(pthread_rwlock_t *rwlock);
int       pthread_rwlock_trywrlock(pthread_rwlock_t *rwlock);
int       pthread_rwlock_timedwrlock(pthread_rwlock_t *rwlock, const struct timespec *abstime);
int       pthread_rwlock_unlock(pthread_rwlock_t *rwlock);

int       pthread_key_create(pthread_key_t *key, void (*destructor)(void *));
int       pthread_key_delete(pthread_key_t key);
void     *pthread_getspecific(pthread_key_t key);
int       pthread_setspecific(pthread_key_t key, const void *value);

int       pthread_once(pthread_once_t *once, void (*init)(void));

#ifdef __cplusplus
}
#endif

#endif
