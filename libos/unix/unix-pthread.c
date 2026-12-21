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

#include "local-unix.h"
#include "context.h"
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * User-level POSIX threads. All threads are in one process and one
 * kernel thread. The scheduler is cooperative: a thread runs until it
 * blocks on a mutex, a condition variable, a lock, a semaphore or a join,
 * or until it sleeps or calls sched_yield. A system call that blocks
 * (for example read) stops all threads. Because only one thread runs at a
 * time, the single-thread C library is safe to use from all threads.
 *
 * errno is one variable. The scheduler keeps the value of each thread
 * when it changes threads.
 */

#ifndef PTHREAD_KEYS_MAX
#define PTHREAD_KEYS_MAX 128
#endif
#ifndef PTHREAD_DESTRUCTOR_ITERATIONS
#define PTHREAD_DESTRUCTOR_ITERATIONS 4
#endif
#define PT_STACK_DEFAULT (128 * 1024)
#define PT_STACK_MIN     (16 * 1024)
#define PT_ATFORK_MAX    16

enum pt_state {
    PT_READY,   /* running, or in the run queue */
    PT_BLOCKED, /* in a wait queue, or sleeping */
    PT_EXITED,  /* finished; the joiner gets the value */
};

struct __pthread {
    ucontext_t                uc;       /* registers, when not running */
    struct __pthread         *all_next; /* the list of all threads */
    struct __pthread         *q_next;   /* the run queue or a wait queue */
    struct __pthread        **waitq;    /* the wait queue it is on, or NULL */
    enum pt_state             state;
    void                     *(*start)(void *);
    void                     *arg;
    void                     *retval;
    struct __pthread         *joiner;
    int                       detached;
    int                       wait_mode; /* rwlock: 1 for a writer */
    void                     *stack;     /* stack from __unix_stack_alloc, or NULL */
#ifdef CTX_TP
    void                     *tls; /* memory of the TLS block, from __unix_tls_new */
#endif
    size_t                    stacksize;
    int                       saved_errno;
    int                       timed; /* nonzero if wake is a deadline */
    int                       timed_out;
    int                       cancellable; /* waits at a cancellation point */
    struct timespec           wake;
    int                       cancel_state;
    int                       cancel_type;
    int                       cancel_pending;
    struct __pthread_cleanup *cleanup;
    int                       policy;
    struct sched_param        param;
    const void               *tsd[PTHREAD_KEYS_MAX];
    struct pt_dtor           *dtors; /* the C++ thread_local destructors, last first */
};

/* A destructor of a C++ thread_local object (__cxa_thread_atexit_impl). */
struct pt_dtor {
    struct pt_dtor *next;
    void            (*fn)(void *);
    void           *obj;
};

/* The thread that called main. It uses the stack of the process. */
static struct __pthread  pt_main = { .state = PT_READY };
static struct __pthread *pt_current = &pt_main;
static struct __pthread *pt_all = &pt_main;
static struct __pthread *pt_run_head, *pt_run_tail;
int                      __pt_active;
static int               pt_concurrency;

static struct {
    int  in_use;
    void (*destructor)(void *);
} pt_keys[PTHREAD_KEYS_MAX];

static struct {
    void (*prepare)(void);
    void (*parent)(void);
    void (*child)(void);
} pt_atfork[PT_ATFORK_MAX];
static int pt_natfork;

/* Put t at the end of the run queue. */
static void
pt_ready(struct __pthread *t)
{
    t->state = PT_READY;
    t->q_next = NULL;
    if (pt_run_tail)
        pt_run_tail->q_next = t;
    else
        pt_run_head = t;
    pt_run_tail = t;
}

/* Take the first thread from the run queue, or NULL. */
static struct __pthread *
pt_next_ready(void)
{
    struct __pthread *t = pt_run_head;
    if (t) {
        pt_run_head = t->q_next;
        if (!pt_run_head)
            pt_run_tail = NULL;
        t->q_next = NULL;
    }
    return t;
}

/* Put t at the end of the wait queue *q. */
static void
pt_enqueue(struct __pthread **q, struct __pthread *t)
{
    t->q_next = NULL;
    t->waitq = q;
    while (*q)
        q = &(*q)->q_next;
    *q = t;
}

/* Take the first thread from the wait queue *q, or NULL. */
static struct __pthread *
pt_dequeue(struct __pthread **q)
{
    struct __pthread *t = *q;
    if (t) {
        *q = t->q_next;
        t->q_next = NULL;
        t->waitq = NULL;
    }
    return t;
}

/* Remove t from the wait queue it is on. */
static void
pt_unqueue(struct __pthread *t)
{
    struct __pthread **q = t->waitq;
    if (!q)
        return;
    while (*q && *q != t)
        q = &(*q)->q_next;
    if (*q)
        *q = t->q_next;
    t->q_next = NULL;
    t->waitq = NULL;
}

/* Wake t from a wait queue or a sleep: put it in the run queue. */
static void
pt_wake(struct __pthread *t)
{
    pt_unqueue(t);
    t->timed = 0;
    pt_ready(t);
}

/* Give back the memory of exited, detached threads. */
static struct __pthread *pt_dead;

/* Give back the memory of thread t. t is not the current thread. */
static void
pt_free(struct __pthread *t)
{
    struct __pthread **p;
    for (p = &pt_all; *p; p = &(*p)->all_next)
        if (*p == t) {
            *p = t->all_next;
            break;
        }
    if (t->stack)
        __unix_stack_free(t->stack, t->stacksize);
#ifdef CTX_TP
    free(t->tls);
#endif
    if (t != &pt_main)
        free(t);
}

/* Free the detached threads that exited, other than the current one. */
static void
pt_reap(void)
{
    struct __pthread **p = &pt_dead;
    while (*p) {
        struct __pthread *t = *p;
        if (t == pt_current) {
            p = &t->q_next;
            continue;
        }
        *p = t->q_next;
        pt_free(t);
    }
}

/* Get the current time of the realtime clock. */
void
__unix_now(struct timespec *ts)
{
    clock_gettime(CLOCK_REALTIME, ts);
}

/* Change a relative time into an absolute deadline. */
void
__unix_deadline(struct timespec *abs, const struct timespec *rel)
{
    __unix_now(abs);
    abs->tv_sec += rel->tv_sec;
    abs->tv_nsec += rel->tv_nsec;
    while (abs->tv_nsec >= 1000000000L) {
        abs->tv_nsec -= 1000000000L;
        abs->tv_sec++;
    }
}

/* Compare two times. Return less than, equal to or more than zero. */
int
__unix_timecmp(const struct timespec *a, const struct timespec *b)
{
    if (a->tv_sec != b->tv_sec)
        return a->tv_sec < b->tv_sec ? -1 : 1;
    if (a->tv_nsec != b->tv_nsec)
        return a->tv_nsec < b->tv_nsec ? -1 : 1;
    return 0;
}

/*
 * Wake the threads whose deadline is past. Put the earliest deadline that
 * is not past in *next and return 1, or return 0 if no thread waits for a
 * time.
 */
static int
pt_check_timers(struct timespec *next)
{
    struct timespec   now;
    struct __pthread *t;
    int               have = 0;

    __unix_now(&now);
    for (t = pt_all; t; t = t->all_next) {
        if (t->state != PT_BLOCKED || !t->timed)
            continue;
        if (__unix_timecmp(&t->wake, &now) <= 0) {
            t->timed_out = 1;
            pt_wake(t);
        } else if (!have || __unix_timecmp(&t->wake, next) < 0) {
            *next = t->wake;
            have = 1;
        }
    }
    return have;
}

/* Nonzero if a thread that did not exit is still in the program. */
static int
pt_any_alive(void)
{
    struct __pthread *t;
    for (t = pt_all; t; t = t->all_next)
        if (t->state != PT_EXITED)
            return 1;
    return 0;
}

/*
 * Run the next thread. The current thread must already be in the run
 * queue (a yield), in a wait queue or sleeping (blocked), or exited.
 * Returns when the scheduler runs the current thread again.
 */
static void
pt_schedule(void)
{
    struct __pthread *self = pt_current;
    struct __pthread *next;
    struct timespec   when;

    for (;;) {
        int timers = pt_check_timers(&when);
        next = pt_next_ready();
        if (next)
            break;
        if (timers) {
            struct timespec now, rel;
            __unix_now(&now);
            rel.tv_sec = when.tv_sec - now.tv_sec;
            rel.tv_nsec = when.tv_nsec - now.tv_nsec;
            if (rel.tv_nsec < 0) {
                rel.tv_nsec += 1000000000L;
                rel.tv_sec--;
            }
            if (rel.tv_sec >= 0)
                __unix_nanosleep(&rel, NULL);
            continue;
        }
        if (!pt_any_alive())
            exit(0);
        /* All threads wait. Only a signal handler can wake one now (for
         * example with sem_post), as on other systems. */
        pause();
    }
    if (next == self)
        return;
    self->saved_errno = errno;
    pt_current = next;
    if (__unix_ctx_save(&self->uc.uc_mcontext) == 0)
        __unix_ctx_load(&next->uc.uc_mcontext, 1);
    /* The scheduler runs this thread again. */
    errno = self->saved_errno;
    pt_reap();
}

/* Block the current thread on wait queue q (or on no queue if q is NULL),
 * with an optional deadline. If cancellable is nonzero, pthread_cancel
 * wakes the thread. Returns ETIMEDOUT if the deadline came first, else 0. */
static int
pt_block(struct __pthread **q, const struct timespec *abstime, int cancellable)
{
    struct __pthread *self = pt_current;
    self->state = PT_BLOCKED;
    self->timed_out = 0;
    self->cancellable = cancellable;
    if (q)
        pt_enqueue(q, self);
    if (abstime) {
        self->timed = 1;
        self->wake = *abstime;
    } else {
        self->timed = 0;
    }
    pt_schedule();
    self->cancellable = 0;
    return self->timed_out ? ETIMEDOUT : 0;
}

/* Let the next ready thread run. */
void
__pt_yield(void)
{
    if (!__pt_active)
        return;
    pt_ready(pt_current);
    pt_schedule();
}

/* Stop the current thread until a deadline. Return ETIMEDOUT at the deadline. */
int
__pt_sleep_until(const struct timespec *abstime)
{
    pt_block(NULL, abstime, 1);
    if (pt_current->cancel_pending && pt_current->cancel_state == PTHREAD_CANCEL_ENABLE)
        return EINTR;
    return 0;
}

/* Calls the C++ thread_local destructors of thread t, the last one
   registered first. A destructor can register more. */
static void
pt_run_dtors(struct __pthread *t)
{
    struct pt_dtor *d;
    while ((d = t->dtors) != NULL) {
        t->dtors = d->next;
        d->fn(d->obj);
        free(d);
    }
}

/* Calls the main thread's thread_local destructors when the program
   ends. */
static void
pt_main_dtors(void)
{
    pt_run_dtors(&pt_main);
}

int __cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso);

/* Registers the destructor of a C++ thread_local object of the current
   thread (libc++abi's __cxa_thread_atexit calls it). It runs when the
   thread ends, before the key destructors, or when the program ends for
   the main thread. Returns 0, or -1 if there is no memory. */
int
__cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso)
{
    static int      registered;
    struct pt_dtor *d = malloc(sizeof *d);
    (void)dso;
    if (!d)
        return -1;
    if (pt_current == &pt_main && !registered) {
        registered = 1;
        atexit(pt_main_dtors);
    }
    d->fn = fn;
    d->obj = obj;
    d->next = pt_current->dtors;
    pt_current->dtors = d;
    return 0;
}

/* Run the cleanup handlers, the thread_local destructors and the key
   destructors, then end the thread. */
__noreturn static void
pt_exit(void *value)
{
    struct __pthread *self = pt_current;
    int               iter, k, again;

    while (self->cleanup) {
        struct __pthread_cleanup *c = self->cleanup;
        self->cleanup = c->__next;
        c->__routine(c->__arg);
    }
    pt_run_dtors(self);
    for (iter = 0; iter < PTHREAD_DESTRUCTOR_ITERATIONS; iter++) {
        again = 0;
        for (k = 0; k < PTHREAD_KEYS_MAX; k++) {
            void *v = (void *)self->tsd[k];
            if (pt_keys[k].in_use && pt_keys[k].destructor && v) {
                self->tsd[k] = NULL;
                pt_keys[k].destructor(v);
                again = 1;
            }
        }
        if (!again)
            break;
    }
    self->retval = value;
    self->state = PT_EXITED;
    if (self->joiner) {
        pt_wake(self->joiner);
        self->joiner = NULL;
    }
    if (self->detached && self != &pt_main) {
        self->q_next = pt_dead;
        pt_dead = self;
    }
    if (!pt_any_alive())
        exit(0);
    pt_schedule();
    /* An exited thread does not run again. */
    abort();
}

/* Stop the current thread and keep its result for pthread_join. */
void
pthread_exit(void *value)
{
    pt_exit(value);
}

/* The first code of a new thread. */
static void
pt_entry(void)
{
    struct __pthread *self = pt_current;
    errno = 0;
    pt_reap();
    pt_exit(self->start(self->arg));
}

/* Initialize a thread attributes object with the default values. */
int
pthread_attr_init(pthread_attr_t *attr)
{
    memset(attr, 0, sizeof(*attr));
    attr->__detachstate = PTHREAD_CREATE_JOINABLE;
    attr->__inheritsched = PTHREAD_INHERIT_SCHED;
    attr->__schedpolicy = SCHED_OTHER;
    attr->__scope = PTHREAD_SCOPE_PROCESS;
    attr->__stacksize = PT_STACK_DEFAULT;
    attr->__guardsize = 0;
    return 0;
}

/* Destroy a thread attributes object. */
int
pthread_attr_destroy(pthread_attr_t *attr)
{
    (void)attr;
    return 0;
}

/* Get the detachstate attribute of a thread attributes object. */
int
pthread_attr_getdetachstate(const pthread_attr_t *attr, int *state)
{
    *state = attr->__detachstate;
    return 0;
}

/* Set the detachstate attribute of a thread attributes object. */
int
pthread_attr_setdetachstate(pthread_attr_t *attr, int state)
{
    if (state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
        return EINVAL;
    attr->__detachstate = state;
    return 0;
}

/* Get the guardsize attribute of a thread attributes object. */
int
pthread_attr_getguardsize(const pthread_attr_t *attr, size_t *size)
{
    *size = attr->__guardsize;
    return 0;
}

/* Set the guardsize attribute of a thread attributes object. */
int
pthread_attr_setguardsize(pthread_attr_t *attr, size_t size)
{
    attr->__guardsize = size;
    return 0;
}

/* Get the inheritsched attribute of a thread attributes object. */
int
pthread_attr_getinheritsched(const pthread_attr_t *attr, int *inherit)
{
    *inherit = attr->__inheritsched;
    return 0;
}

/* Set the inheritsched attribute of a thread attributes object. */
int
pthread_attr_setinheritsched(pthread_attr_t *attr, int inherit)
{
    if (inherit != PTHREAD_INHERIT_SCHED && inherit != PTHREAD_EXPLICIT_SCHED)
        return EINVAL;
    attr->__inheritsched = inherit;
    return 0;
}

/* Get the schedparam attribute of a thread attributes object. */
int
pthread_attr_getschedparam(const pthread_attr_t *attr, struct sched_param *param)
{
    *param = attr->__schedparam;
    return 0;
}

/* Set the schedparam attribute of a thread attributes object. */
int
pthread_attr_setschedparam(pthread_attr_t *attr, const struct sched_param *param)
{
    if (param->sched_priority < sched_get_priority_min(attr->__schedpolicy)
        || param->sched_priority > sched_get_priority_max(attr->__schedpolicy))
        return EINVAL;
    attr->__schedparam = *param;
    return 0;
}

/* Get the schedpolicy attribute of a thread attributes object. */
int
pthread_attr_getschedpolicy(const pthread_attr_t *attr, int *policy)
{
    *policy = attr->__schedpolicy;
    return 0;
}

/* Set the schedpolicy attribute of a thread attributes object. */
int
pthread_attr_setschedpolicy(pthread_attr_t *attr, int policy)
{
    if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR)
        return EINVAL;
    attr->__schedpolicy = policy;
    return 0;
}

/* Get the scope attribute of a thread attributes object. */
int
pthread_attr_getscope(const pthread_attr_t *attr, int *scope)
{
    *scope = attr->__scope;
    return 0;
}

/* Set the scope attribute of a thread attributes object. */
int
pthread_attr_setscope(pthread_attr_t *attr, int scope)
{
    if (scope == PTHREAD_SCOPE_SYSTEM)
        return ENOTSUP;
    if (scope != PTHREAD_SCOPE_PROCESS)
        return EINVAL;
    attr->__scope = scope;
    return 0;
}

/* Get the stackaddr attribute of a thread attributes object. */
int
pthread_attr_getstackaddr(const pthread_attr_t *attr, void **addr)
{
    *addr = attr->__stackaddr;
    return 0;
}

/* Set the stackaddr attribute of a thread attributes object. */
int
pthread_attr_setstackaddr(pthread_attr_t *attr, void *addr)
{
    attr->__stackaddr = addr;
    return 0;
}

/* Get the stacksize attribute of a thread attributes object. */
int
pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *size)
{
    *size = attr->__stacksize;
    return 0;
}

/* Set the stacksize attribute of a thread attributes object. */
int
pthread_attr_setstacksize(pthread_attr_t *attr, size_t size)
{
    if (size < PT_STACK_MIN)
        return EINVAL;
    attr->__stacksize = size;
    return 0;
}

/* Get the stack attribute of a thread attributes object. */
int
pthread_attr_getstack(const pthread_attr_t *attr, void **addr, size_t *size)
{
    *size = attr->__stacksize;
    *addr = attr->__stackaddr ? (char *)attr->__stackaddr - attr->__stacksize : NULL;
    return 0;
}

/* Set the stack attribute of a thread attributes object. */
int
pthread_attr_setstack(pthread_attr_t *attr, void *addr, size_t size)
{
    if (size < PT_STACK_MIN)
        return EINVAL;
    attr->__stacksize = size;
    attr->__stackaddr = (char *)addr + size;
    return 0;
}

/* Make a new thread that runs a function with an argument. */
int
pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    pthread_attr_t    def;
    struct __pthread *t;
    void             *base;

    if (!attr) {
        pthread_attr_init(&def);
        attr = &def;
    }
    t = calloc(1, sizeof(*t));
    if (!t)
        return EAGAIN;
    if (attr->__stackaddr) {
        /* The stack address of UNIX 98 is the top of the stack. */
        base = (char *)attr->__stackaddr - attr->__stacksize;
    } else {
        base = __unix_stack_alloc(attr->__stacksize);
        if (!base) {
            free(t);
            return EAGAIN;
        }
        t->stack = base;
        t->stacksize = attr->__stacksize;
    }
    t->start = start;
    t->arg = arg;
    t->detached = attr->__detachstate == PTHREAD_CREATE_DETACHED;
    t->cancel_state = PTHREAD_CANCEL_ENABLE;
    t->cancel_type = PTHREAD_CANCEL_DEFERRED;
    if (attr->__inheritsched == PTHREAD_EXPLICIT_SCHED) {
        t->policy = attr->__schedpolicy;
        t->param = attr->__schedparam;
    } else {
        t->policy = pt_current->policy;
        t->param = pt_current->param;
    }
    t->uc.uc_stack.ss_sp = base;
    t->uc.uc_stack.ss_size = attr->__stacksize;
    t->uc.uc_link = NULL;
    makecontext(&t->uc, pt_entry, 0);
#ifdef CTX_TP
    {
        /* The thread pointer of the new thread: its own TLS block. */
        void *tp = __unix_tls_new(&t->tls);
        if (tp) {
            memcpy((char *)&t->uc.uc_mcontext + CTX_TP, &tp, sizeof(tp));
        } else if (t->tls == NULL && __unix_tls_size() != 0) {
            if (t->stack)
                __unix_stack_free(t->stack, t->stacksize);
            free(t);
            return EAGAIN;
        }
    }
#endif

    if (!__pt_active) {
        __pt_active = 1;
        pt_main.cancel_state = PTHREAD_CANCEL_ENABLE;
        pt_main.cancel_type = PTHREAD_CANCEL_DEFERRED;
    }
    t->all_next = pt_all;
    pt_all = t;
    pt_ready(t);
    *thread = t;
    return 0;
}

/* Nonzero if t is a thread of this process that was not freed. */
static int
pt_valid(pthread_t t)
{
    struct __pthread *p;
    for (p = pt_all; p; p = p->all_next)
        if (p == t)
            return 1;
    return 0;
}

/* Wait for a thread to stop and get its result. */
int
pthread_join(pthread_t t, void **value)
{
    if (!pt_valid(t))
        return ESRCH;
    if (t == pt_current)
        return EDEADLK;
    if (t->detached || t->joiner)
        return EINVAL;
    __pt_testcancel();
    while (t->state != PT_EXITED) {
        t->joiner = pt_current;
        pt_block(NULL, NULL, 1);
        if (t->state != PT_EXITED) {
            /* pthread_cancel woke this thread. */
            t->joiner = NULL;
            __pt_testcancel();
        }
    }
    if (value)
        *value = t->retval;
    pt_free(t);
    return 0;
}

/* Release the resources of a thread when it stops. */
int
pthread_detach(pthread_t t)
{
    if (!pt_valid(t))
        return ESRCH;
    if (t->detached)
        return EINVAL;
    t->detached = 1;
    if (t->state == PT_EXITED && t != pt_current && t != &pt_main)
        pt_free(t);
    return 0;
}

/* Get the identifier of the current thread. */
pthread_t
pthread_self(void)
{
    return pt_current;
}

/* Compare two thread identifiers. */
int
pthread_equal(pthread_t a, pthread_t b)
{
    return a == b;
}

/* Get the concurrency level hint. */
int
pthread_getconcurrency(void)
{
    return pt_concurrency;
}

/* Set the concurrency level hint. */
int
pthread_setconcurrency(int level)
{
    if (level < 0)
        return EINVAL;
    pt_concurrency = level;
    return 0;
}

/* Get the scheduling policy and parameters of a thread. */
int
pthread_getschedparam(pthread_t t, int *policy, struct sched_param *param)
{
    if (!pt_valid(t))
        return ESRCH;
    *policy = t->policy;
    *param = t->param;
    return 0;
}

/* Set the scheduling policy and parameters of a thread. */
int
pthread_setschedparam(pthread_t t, int policy, const struct sched_param *param)
{
    if (!pt_valid(t))
        return ESRCH;
    if (policy != SCHED_OTHER && policy != SCHED_FIFO && policy != SCHED_RR)
        return EINVAL;
    if (param->sched_priority < sched_get_priority_min(policy)
        || param->sched_priority > sched_get_priority_max(policy))
        return EINVAL;
    t->policy = policy;
    t->param = *param;
    return 0;
}

/* Make a key for thread-specific data. */
int
pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
    int k;
    for (k = 0; k < PTHREAD_KEYS_MAX; k++)
        if (!pt_keys[k].in_use) {
            struct __pthread *t;
            pt_keys[k].in_use = 1;
            pt_keys[k].destructor = destructor;
            for (t = pt_all; t; t = t->all_next)
                t->tsd[k] = NULL;
            *key = (pthread_key_t)k;
            return 0;
        }
    return EAGAIN;
}

/* Delete a key for thread-specific data. */
int
pthread_key_delete(pthread_key_t key)
{
    if (key >= PTHREAD_KEYS_MAX || !pt_keys[key].in_use)
        return EINVAL;
    pt_keys[key].in_use = 0;
    pt_keys[key].destructor = NULL;
    return 0;
}

/* Get the thread-specific value of a key. */
void *
pthread_getspecific(pthread_key_t key)
{
    if (key >= PTHREAD_KEYS_MAX)
        return NULL;
    return (void *)pt_current->tsd[key];
}

/* Set the thread-specific value of a key. */
int
pthread_setspecific(pthread_key_t key, const void *value)
{
    if (key >= PTHREAD_KEYS_MAX || !pt_keys[key].in_use)
        return EINVAL;
    pt_current->tsd[key] = value;
    return 0;
}

/* Call an initialization function one time only. */
int
pthread_once(pthread_once_t *once, void (*init)(void))
{
    /* 0: not done; 1: init runs (and can block); 2: done. */
    while (once->__state == 1)
        __pt_yield();
    if (once->__state == 0) {
        once->__state = 1;
        init();
        once->__state = 2;
    }
    return 0;
}

/* Initialize a mutex attributes object with the default values. */
int
pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    memset(attr, 0, sizeof(*attr));
    attr->__type = PTHREAD_MUTEX_DEFAULT;
    return 0;
}

/* Destroy a mutex attributes object. */
int
pthread_mutexattr_destroy(pthread_mutexattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Get the type attribute of a mutex attributes object. */
int
pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *type)
{
    *type = attr->__type;
    return 0;
}

/* Set the type attribute of a mutex attributes object. */
int
pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
    if (type != PTHREAD_MUTEX_NORMAL && type != PTHREAD_MUTEX_ERRORCHECK
        && type != PTHREAD_MUTEX_RECURSIVE)
        return EINVAL;
    attr->__type = type;
    return 0;
}

/* Get the pshared attribute of a mutex attributes object. */
int
pthread_mutexattr_getpshared(const pthread_mutexattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Set the pshared attribute of a mutex attributes object. */
int
pthread_mutexattr_setpshared(pthread_mutexattr_t *attr, int pshared)
{
    if (pshared == PTHREAD_PROCESS_SHARED)
        return ENOTSUP;
    if (pshared != PTHREAD_PROCESS_PRIVATE)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Get the protocol attribute of a mutex attributes object. */
int
pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol)
{
    *protocol = attr->__protocol;
    return 0;
}

/* Set the protocol attribute of a mutex attributes object. */
int
pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol)
{
    if (protocol != PTHREAD_PRIO_NONE && protocol != PTHREAD_PRIO_INHERIT
        && protocol != PTHREAD_PRIO_PROTECT)
        return EINVAL;
    attr->__protocol = protocol;
    return 0;
}

/* Get the prioceiling attribute of a mutex attributes object. */
int
pthread_mutexattr_getprioceiling(const pthread_mutexattr_t *attr, int *ceiling)
{
    *ceiling = attr->__prioceiling;
    return 0;
}

/* Set the prioceiling attribute of a mutex attributes object. */
int
pthread_mutexattr_setprioceiling(pthread_mutexattr_t *attr, int ceiling)
{
    attr->__prioceiling = ceiling;
    return 0;
}

/* Initialize a mutex. */
int
pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr)
{
    memset(m, 0, sizeof(*m));
    m->__type = attr ? attr->__type : PTHREAD_MUTEX_DEFAULT;
    m->__prioceiling = attr ? attr->__prioceiling : 0;
    return 0;
}

/* Destroy a mutex. */
int
pthread_mutex_destroy(pthread_mutex_t *m)
{
    if (m->__owner || m->__waiters)
        return EBUSY;
    return 0;
}

/* Lock m, waiting until abstime if it is not NULL. */
static int
pt_mutex_lock(pthread_mutex_t *m, const struct timespec *abstime)
{
    struct __pthread *self = pt_current;

    if (m->__owner == self) {
        if (m->__type == PTHREAD_MUTEX_RECURSIVE) {
            m->__count++;
            return 0;
        }
        if (m->__type == PTHREAD_MUTEX_ERRORCHECK)
            return EDEADLK;
    }
    if (!m->__owner) {
        m->__owner = self;
        m->__count = 1;
        return 0;
    }
    /* The unlocking thread gives the mutex to the first waiter. */
    while (m->__owner != self) {
        if (pt_block(&m->__waiters, abstime, 0) == ETIMEDOUT && m->__owner != self)
            return ETIMEDOUT;
    }
    return 0;
}

/* Lock a mutex. Wait while a different thread holds it. */
int
pthread_mutex_lock(pthread_mutex_t *m)
{
    return pt_mutex_lock(m, NULL);
}

/* Lock a mutex. Wait until the deadline at most. */
int
pthread_mutex_timedlock(pthread_mutex_t *m, const struct timespec *abstime)
{
    return pt_mutex_lock(m, abstime);
}

/* Lock a mutex if it is free. Do not wait. */
int
pthread_mutex_trylock(pthread_mutex_t *m)
{
    if (m->__owner == pt_current && m->__type == PTHREAD_MUTEX_RECURSIVE) {
        m->__count++;
        return 0;
    }
    if (m->__owner)
        return EBUSY;
    m->__owner = pt_current;
    m->__count = 1;
    return 0;
}

/* Unlock a mutex and wake the next thread that waits. */
int
pthread_mutex_unlock(pthread_mutex_t *m)
{
    struct __pthread *next;

    if (m->__owner != pt_current)
        return EPERM;
    if (--m->__count > 0)
        return 0;
    next = pt_dequeue(&m->__waiters);
    m->__owner = next;
    if (next) {
        m->__count = 1;
        next->timed = 0;
        pt_ready(next);
    }
    return 0;
}

/* Get the priority ceiling of a mutex. */
int
pthread_mutex_getprioceiling(const pthread_mutex_t *m, int *ceiling)
{
    *ceiling = m->__prioceiling;
    return 0;
}

/* Set the priority ceiling of a mutex. */
int
pthread_mutex_setprioceiling(pthread_mutex_t *m, int ceiling, int *old)
{
    int r = pthread_mutex_lock(m);
    if (r)
        return r;
    if (old)
        *old = m->__prioceiling;
    m->__prioceiling = ceiling;
    return pthread_mutex_unlock(m);
}

/* Initialize a condition variable attributes object with the default values. */
int
pthread_condattr_init(pthread_condattr_t *attr)
{
    attr->__pshared = PTHREAD_PROCESS_PRIVATE;
    return 0;
}

/* Destroy a condition variable attributes object. */
int
pthread_condattr_destroy(pthread_condattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Get the pshared attribute of a condition variable attributes object. */
int
pthread_condattr_getpshared(const pthread_condattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Set the pshared attribute of a condition variable attributes object. */
int
pthread_condattr_setpshared(pthread_condattr_t *attr, int pshared)
{
    if (pshared == PTHREAD_PROCESS_SHARED)
        return ENOTSUP;
    if (pshared != PTHREAD_PROCESS_PRIVATE)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Initialize a condition variable. */
int
pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr)
{
    (void)attr;
    c->__waiters = NULL;
    return 0;
}

/* Destroy a condition variable. */
int
pthread_cond_destroy(pthread_cond_t *c)
{
    if (c->__waiters)
        return EBUSY;
    return 0;
}

/* Wait on c with m locked, until abstime if it is not NULL. */
static int
pt_cond_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *abstime)
{
    struct __pthread *self = pt_current;
    int               count, r;

    if (m->__owner != self)
        return EPERM;
    __pt_testcancel();
    /* Give the mutex away completely, also a recursive one. */
    count = m->__count;
    m->__count = 1;
    pthread_mutex_unlock(m);
    r = pt_block(&c->__waiters, abstime, 1);
    pt_mutex_lock(m, NULL);
    m->__count = count;
    if (self->cancel_pending)
        __pt_testcancel();
    return r;
}

/* Unlock the mutex and wait for a signal on the condition variable. */
int
pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m)
{
    return pt_cond_wait(c, m, NULL);
}

/* Wait for a signal on the condition variable until the deadline at most. */
int
pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *abstime)
{
    if (abstime->tv_nsec < 0 || abstime->tv_nsec >= 1000000000L)
        return EINVAL;
    return pt_cond_wait(c, m, abstime);
}

/* Wake one thread that waits on the condition variable. */
int
pthread_cond_signal(pthread_cond_t *c)
{
    struct __pthread *t = pt_dequeue(&c->__waiters);
    if (t) {
        t->timed = 0;
        pt_ready(t);
    }
    return 0;
}

/* Wake all threads that wait on the condition variable. */
int
pthread_cond_broadcast(pthread_cond_t *c)
{
    struct __pthread *t;
    while ((t = pt_dequeue(&c->__waiters)) != NULL) {
        t->timed = 0;
        pt_ready(t);
    }
    return 0;
}

/* Initialize a read-write lock attributes object with the default values. */
int
pthread_rwlockattr_init(pthread_rwlockattr_t *attr)
{
    attr->__pshared = PTHREAD_PROCESS_PRIVATE;
    return 0;
}

/* Destroy a read-write lock attributes object. */
int
pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Get the pshared attribute of a read-write lock attributes object. */
int
pthread_rwlockattr_getpshared(const pthread_rwlockattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Set the pshared attribute of a read-write lock attributes object. */
int
pthread_rwlockattr_setpshared(pthread_rwlockattr_t *attr, int pshared)
{
    if (pshared == PTHREAD_PROCESS_SHARED)
        return ENOTSUP;
    if (pshared != PTHREAD_PROCESS_PRIVATE)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Initialize a read-write lock. */
int
pthread_rwlock_init(pthread_rwlock_t *rw, const pthread_rwlockattr_t *attr)
{
    (void)attr;
    memset(rw, 0, sizeof(*rw));
    return 0;
}

/* Destroy a read-write lock. */
int
pthread_rwlock_destroy(pthread_rwlock_t *rw)
{
    if (rw->__writer || rw->__readers || rw->__waiters)
        return EBUSY;
    return 0;
}

/* Lock a read-write lock for read if possible. Do not wait. */
int
pthread_rwlock_tryrdlock(pthread_rwlock_t *rw)
{
    if (rw->__writer || rw->__waiters)
        return EBUSY;
    rw->__readers++;
    return 0;
}

/* Lock a read-write lock for read. */
int
pthread_rwlock_rdlock(pthread_rwlock_t *rw)
{
    struct __pthread *self = pt_current;
    if (rw->__writer == self)
        return EDEADLK;
    if (!rw->__writer && !rw->__waiters) {
        rw->__readers++;
        return 0;
    }
    /* The unlocking thread counts this reader in when it wakes it. */
    self->wait_mode = 0;
    pt_block(&rw->__waiters, NULL, 0);
    return 0;
}

/* Lock a read-write lock for write if possible. Do not wait. */
int
pthread_rwlock_trywrlock(pthread_rwlock_t *rw)
{
    if (rw->__writer || rw->__readers)
        return EBUSY;
    rw->__writer = pt_current;
    return 0;
}

/* Lock a read-write lock for write. */
int
pthread_rwlock_wrlock(pthread_rwlock_t *rw)
{
    struct __pthread *self = pt_current;
    if (rw->__writer == self)
        return EDEADLK;
    if (!rw->__writer && !rw->__readers && !rw->__waiters) {
        rw->__writer = self;
        return 0;
    }
    self->wait_mode = 1;
    pt_block(&rw->__waiters, NULL, 0);
    return 0;
}

/* Unlock a read-write lock. */
int
pthread_rwlock_unlock(pthread_rwlock_t *rw)
{
    struct __pthread *t;

    if (rw->__writer == pt_current)
        rw->__writer = NULL;
    else if (rw->__readers > 0)
        rw->__readers--;
    else
        return EPERM;
    if (rw->__writer || rw->__readers)
        return 0;
    /* Give the lock to the first writer, or to the readers at the front
     * of the queue. */
    t = rw->__waiters;
    if (t && t->wait_mode) {
        pt_dequeue(&rw->__waiters);
        rw->__writer = t;
        pt_ready(t);
        return 0;
    }
    while ((t = rw->__waiters) != NULL && !t->wait_mode) {
        pt_dequeue(&rw->__waiters);
        rw->__readers++;
        pt_ready(t);
    }
    return 0;
}

/* Push a cleanup handler for the current thread. */
void
__pthread_cleanup_push(struct __pthread_cleanup *c, void (*routine)(void *), void *arg)
{
    c->__routine = routine;
    c->__arg = arg;
    c->__next = pt_current->cleanup;
    pt_current->cleanup = c;
}

/* Pop a cleanup handler and call it if execute is not zero. */
void
__pthread_cleanup_pop(struct __pthread_cleanup *c, int execute)
{
    pt_current->cleanup = c->__next;
    if (execute)
        c->__routine(c->__arg);
}

/* Enable or disable cancellation of the current thread. */
int
pthread_setcancelstate(int state, int *old)
{
    if (state != PTHREAD_CANCEL_ENABLE && state != PTHREAD_CANCEL_DISABLE)
        return EINVAL;
    if (old)
        *old = pt_current->cancel_state;
    pt_current->cancel_state = state;
    return 0;
}

/* Set the cancellation type of the current thread. */
int
pthread_setcanceltype(int type, int *old)
{
    if (type != PTHREAD_CANCEL_DEFERRED && type != PTHREAD_CANCEL_ASYNCHRONOUS)
        return EINVAL;
    if (old)
        *old = pt_current->cancel_type;
    pt_current->cancel_type = type;
    return 0;
}

/* Stop the current thread if a cancellation request is pending. */
void
__pt_testcancel(void)
{
    struct __pthread *self = pt_current;
    if (self->cancel_pending && self->cancel_state == PTHREAD_CANCEL_ENABLE) {
        self->cancel_pending = 0;
        pt_exit(PTHREAD_CANCELED);
    }
}

/* Make a cancellation point. */
void
pthread_testcancel(void)
{
    __pt_testcancel();
}

/* Send a cancellation request to a thread. */
int
pthread_cancel(pthread_t t)
{
    if (!pt_valid(t) || t->state == PT_EXITED)
        return ESRCH;
    t->cancel_pending = 1;
    if (t == pt_current) {
        if (t->cancel_type == PTHREAD_CANCEL_ASYNCHRONOUS)
            __pt_testcancel();
        return 0;
    }
    /* A thread that waits at a cancellation point acts on the request
     * when it runs again. A thread that waits for a mutex or a lock does
     * not stop waiting. */
    if (t->state == PT_BLOCKED && t->cancellable && t->cancel_state == PTHREAD_CANCEL_ENABLE)
        pt_wake(t);
    return 0;
}

/* Register the handlers that fork calls. */
int
pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
    if (pt_natfork >= PT_ATFORK_MAX)
        return ENOMEM;
    pt_atfork[pt_natfork].prepare = prepare;
    pt_atfork[pt_natfork].parent = parent;
    pt_atfork[pt_natfork].child = child;
    pt_natfork++;
    return 0;
}

/* Call the prepare handlers of pthread_atfork, in reverse order. */
void
__pt_fork_prepare(void)
{
    int i;
    for (i = pt_natfork - 1; i >= 0; i--)
        if (pt_atfork[i].prepare)
            pt_atfork[i].prepare();
}

/* Call the parent handlers of pthread_atfork. */
void
__pt_fork_parent(void)
{
    int i;
    for (i = 0; i < pt_natfork; i++)
        if (pt_atfork[i].parent)
            pt_atfork[i].parent();
}

/* Call the child handlers of pthread_atfork and reset the thread state. */
void
__pt_fork_child(void)
{
    int i;

    /* Only the thread that called fork is in the child. The memory of
     * the other threads stays allocated. */
    if (__pt_active) {
        pt_all = pt_current;
        pt_current->all_next = NULL;
        pt_run_head = pt_run_tail = NULL;
        pt_dead = NULL;
    }
    for (i = 0; i < pt_natfork; i++)
        if (pt_atfork[i].child)
            pt_atfork[i].child();
}

/* Send a signal to a thread. */
int
pthread_kill(pthread_t t, int sig)
{
    if (!pt_valid(t) || t->state == PT_EXITED)
        return ESRCH;
    if (sig == 0)
        return 0;
    /* The signal goes to the process; the thread that runs takes it. */
    if (kill(getpid(), sig) < 0)
        return errno;
    return 0;
}

/* Examine or change the signal mask of the current thread. */
int
pthread_sigmask(int how, const sigset_t *set, sigset_t *old)
{
    if (sigprocmask(how, set, old) < 0)
        return errno;
    return 0;
}

/* Let a different thread run. */
int
sched_yield(void)
{
    __pt_yield();
    return 0;
}

/* Get the highest priority of a scheduling policy. */
int
sched_get_priority_max(int policy)
{
    switch (policy) {
    case SCHED_OTHER:
        return 0;
    case SCHED_FIFO:
    case SCHED_RR:
        return 31;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Get the lowest priority of a scheduling policy. */
int
sched_get_priority_min(int policy)
{
    switch (policy) {
    case SCHED_OTHER:
        return 0;
    case SCHED_FIFO:
    case SCHED_RR:
        return 1;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Nonzero if pid is this process (0 or getpid()). */
static int
sched_self(pid_t pid)
{
    if (pid == 0 || pid == getpid())
        return 1;
    errno = ESRCH;
    return 0;
}

/* Get the scheduling parameters of a process. */
int
sched_getparam(pid_t pid, struct sched_param *param)
{
    if (!sched_self(pid))
        return -1;
    param->sched_priority = 0;
    return 0;
}

/* Set the scheduling parameters of a process. */
int
sched_setparam(pid_t pid, const struct sched_param *param)
{
    if (!sched_self(pid))
        return -1;
    if (param->sched_priority != 0) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Get the scheduling policy of a process. */
int
sched_getscheduler(pid_t pid)
{
    if (!sched_self(pid))
        return -1;
    return SCHED_OTHER;
}

/* Set the scheduling policy of a process. */
int
sched_setscheduler(pid_t pid, int policy, const struct sched_param *param)
{
    if (!sched_self(pid))
        return -1;
    /* The process can only have the time-sharing class of the system. */
    if (policy != SCHED_OTHER || param->sched_priority != 0) {
        errno = EPERM;
        return -1;
    }
    return SCHED_OTHER;
}

/* Get the round-robin time slice of a process. */
int
sched_rr_get_interval(pid_t pid, struct timespec *interval)
{
    if (!sched_self(pid))
        return -1;
    interval->tv_sec = 0;
    interval->tv_nsec = 100000000L;
    return 0;
}

/* Put the current thread on a wait queue until a wake or the deadline. */
int
__pt_block_queue(struct __pthread **q, const struct timespec *abstime)
{
    return pt_block(q, abstime, 1);
}

/* Wake the first thread on a wait queue. Return 1 if a thread woke. */
int
__pt_wake_first(struct __pthread **q)
{
    struct __pthread *t = pt_dequeue(q);
    if (!t)
        return 0;
    t->timed = 0;
    pt_ready(t);
    return 1;
}
