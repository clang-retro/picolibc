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

#include "local-xbox.h"
#include <stdlib.h>
#include <string.h>
#include "../os2/include/threads.h"
#include <time.h>

/*
 * Threads for the Xbox: C11 <threads.h> on kernel threads
 * (PsCreateSystemThreadEx), mutants and events, and the thread-local
 * storage that clang's emulated TLS asks for (__emutls_get_address), which
 * is where errno and the C library's other per-thread state live.
 *
 * Each thread's state is a struct thread. A table finds it from the
 * kernel thread (KeGetCurrentThread). Threads started some other way get
 * one on first use.
 */

#define TSS_KEYS              64
#define THREAD_STACK          (256 * 1024)
#define BUCKETS               64

#define DONE                  1
#define DETACHED              2

#define NOTIFICATION_EVENT    0
#define SYNCHRONIZATION_EVENT 1

struct dtor {
    struct dtor *next;
    void         (*func)(void *);
    void        *obj;
};

struct thread {
    thrd_start_t  func;
    void         *arg;
    int           res;
    volatile int  state;  /* DONE, DETACHED */
    __xbox_handle done;   /* event set at the end, for thrd_join */
    __xbox_handle wait;   /* event this thread waits on in cnd_wait */
    void        **emutls; /* its __thread objects, by index */
    size_t        nemutls;
    void         *tss[TSS_KEYS];
    struct dtor  *dtors; /* C++ thread_local objects, newest first */
    struct node  *node;  /* its entry in the table */
};

/* An entry of the table: a kernel thread and its state. Entries are not
   freed: an entry whose kernel thread is NULL is free for a new thread.
   Thus a lookup needs no lock. */
struct node {
    struct node * volatile next;
    void * volatile kthread;
    struct thread * volatile thread;
};

static struct node * volatile table[BUCKETS];

/* Return the bucket of the kernel thread KT. */
static struct node * volatile *
bucket(void *kt)
{
    return &table[((uintptr_t)kt >> 4) % BUCKETS];
}

/* Record that the kernel thread KT has the state T. */
static struct node *
bind(void *kt, struct thread *t)
{
    struct node * volatile *b = bucket(kt);
    for (struct node *n = *b; n; n = n->next) {
        void *none = NULL;
        if (__atomic_compare_exchange_n(&n->kthread, &none, kt, 0, __ATOMIC_ACQ_REL,
                                        __ATOMIC_ACQUIRE)) {
            n->thread = t;
            return n;
        }
    }
    struct node *n = calloc(1, sizeof(*n));
    if (!n)
        abort();
    n->kthread = kt;
    n->thread = t;
    struct node *head = __atomic_load_n(b, __ATOMIC_ACQUIRE);
    do
        n->next = head;
    while (!__atomic_compare_exchange_n(b, &head, n, 1, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE));
    return n;
}

/* Free the entry N for another kernel thread. */
static void
unbind(struct node *n)
{
    n->thread = NULL;
    __atomic_store_n(&n->kthread, NULL, __ATOMIC_RELEASE);
}

/* Return the state of the current thread. Make it if the thread has none:
   the first thread, or one not started by thrd_create. It is not joined,
   and its state stays. */
static struct thread *
self(void)
{
    void *kt = KeGetCurrentThread();
    for (struct node *n = *bucket(kt); n; n = n->next)
        if (__atomic_load_n(&n->kthread, __ATOMIC_ACQUIRE) == kt)
            return n->thread;
    struct thread *t = calloc(1, sizeof(*t));
    if (!t)
        abort();
    t->state = DETACHED;
    t->node = bind(kt, t);
    return t;
}

/* --- __thread variables (clang's emulated TLS) --- */

struct __emutls_control {
    size_t size, align;
    union {
        uintptr_t index;
        void     *address;
    } object;
    void *value; /* the initial value, or NULL for zeros */
};

static uintptr_t emutls_count;

/* Return the address of the current thread's copy of the __thread object
   that C describes. The copy is made on first use. */
void *
__emutls_get_address(struct __emutls_control *c)
{
    uintptr_t index = __atomic_load_n(&c->object.index, __ATOMIC_ACQUIRE);
    if (!index) {
        uintptr_t mine = __atomic_add_fetch(&emutls_count, 1, __ATOMIC_ACQ_REL);
        index = 0;
        if (__atomic_compare_exchange_n(&c->object.index, &index, mine, 0, __ATOMIC_ACQ_REL,
                                        __ATOMIC_ACQUIRE))
            index = mine;
    }
    struct thread *t = self();
    if (index > t->nemutls) {
        size_t n = index + 16;
        void **a = realloc(t->emutls, n * sizeof(void *));
        if (!a)
            abort();
        memset(a + t->nemutls, 0, (n - t->nemutls) * sizeof(void *));
        t->emutls = a;
        t->nemutls = n;
    }
    void **p = &t->emutls[index - 1];
    if (!*p) {
        /* The object, aligned, with what malloc returned before it. */
        size_t align = c->align < sizeof(void *) ? sizeof(void *) : c->align;
        char  *raw = malloc(c->size + align + sizeof(void *));
        if (!raw)
            abort();
        char *obj = (char *)(((uintptr_t)raw + sizeof(void *) + align - 1) & ~(align - 1));
        ((void **)obj)[-1] = raw;
        if (c->value)
            memcpy(obj, c->value, c->size);
        else
            memset(obj, 0, c->size);
        *p = obj;
    }
    return *p;
}

/* --- Destructors of C++ thread_local objects --- */

int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
int __cxa_thread_atexit_impl(void (*func)(void *), void *obj, void *dso);

/* Called by libc++abi for each thread_local object it has made. A thread
   that thrd_create started runs them when it ends; the first thread, and
   threads started some other way, run them at exit. */
int
__cxa_thread_atexit_impl(void (*func)(void *), void *obj, void *dso)
{
    struct thread *t = self();
    if (!t->func)
        return __cxa_atexit(func, obj, dso);
    struct dtor *d = malloc(sizeof(*d));
    if (!d)
        return -1;
    d->func = func;
    d->obj = obj;
    d->next = t->dtors;
    t->dtors = d;
    return 0;
}

/* --- Thread-specific storage --- */

static tss_dtor_t   tss_dtors[TSS_KEYS];
static volatile int tss_used[TSS_KEYS];

/* Make a key with the destructor DTOR. */
int
tss_create(tss_t *key, tss_dtor_t dtor)
{
    for (unsigned i = 0; i < TSS_KEYS; i++)
        if (!__atomic_exchange_n(&tss_used[i], 1, __ATOMIC_ACQ_REL)) {
            tss_dtors[i] = dtor;
            *key = i;
            return thrd_success;
        }
    return thrd_error;
}

/* Return the current thread's value of KEY. */
void *
tss_get(tss_t key)
{
    return key < TSS_KEYS ? self()->tss[key] : NULL;
}

/* Set the current thread's value of KEY. */
int
tss_set(tss_t key, void *val)
{
    if (key >= TSS_KEYS)
        return thrd_error;
    self()->tss[key] = val;
    return thrd_success;
}

/* Free KEY. */
void
tss_delete(tss_t key)
{
    if (key < TSS_KEYS) {
        tss_dtors[key] = NULL;
        __atomic_store_n(&tss_used[key], 0, __ATOMIC_RELEASE);
    }
}

/* --- Threads --- */

/* Free the state of a thread that ended and that nobody joins. */
static void
free_thread(struct thread *t)
{
    if (t->done)
        NtClose(t->done);
    free(t);
}

/* The end of a thread: the destructors of its thread-specific storage and
   its __thread objects, then thrd_join may go on. */
static void
finish(struct thread *t)
{
    /* thread_local objects first: their destructors may use tss. */
    while (t->dtors) {
        struct dtor *d = t->dtors;
        t->dtors = d->next;
        d->func(d->obj);
        free(d);
    }
    for (int round = 0; round < TSS_DTOR_ITERATIONS; round++) {
        int any = 0;
        for (unsigned i = 0; i < TSS_KEYS; i++) {
            void *v = t->tss[i];
            if (v && tss_dtors[i]) {
                t->tss[i] = NULL;
                tss_dtors[i](v);
                any = 1;
            }
        }
        if (!any)
            break;
    }
    if (t->wait)
        NtClose(t->wait);
    void **emutls = t->emutls;
    size_t n = t->nemutls;
    for (size_t i = 0; i < n; i++)
        if (emutls[i])
            free(((void **)emutls[i])[-1]);
    free(emutls);
    unbind(t->node);
    __xbox_handle done = t->done;
    if (__atomic_fetch_or(&t->state, DONE, __ATOMIC_ACQ_REL) & DETACHED)
        free_thread(t);
    else
        NtSetEvent(done, NULL); /* t is the joiner's now */
}

/* The start routine of a thread that thrd_create made. */
static void __attribute__((__stdcall__))
start(void *arg)
{
    struct thread *t = arg;
    t->node = bind(KeGetCurrentThread(), t);
    t->res = t->func(t->arg);
    finish(t);
}

/* Make a thread that calls FUNC(ARG). */
int
thrd_create(thrd_t *thr, thrd_start_t func, void *arg)
{
    self(); /* the creating thread's state */
    struct thread *t = calloc(1, sizeof(*t));
    if (!t)
        return thrd_nomem;
    t->func = func;
    t->arg = arg;
    __xbox_handle h;
    if (!__XBOX_SUCCESS(NtCreateEvent(&t->done, NULL, NOTIFICATION_EVENT, 0))) {
        free(t);
        return thrd_error;
    }
    if (!__XBOX_SUCCESS(PsCreateSystemThreadEx(&h, 0, THREAD_STACK, 0, NULL, start, t, 0, 0,
                                               __xbox_thread_entry))) {
        free_thread(t);
        return thrd_error;
    }
    NtClose(h);
    *thr = (thrd_t)t;
    return thrd_success;
}

/* Return the current thread. */
thrd_t
thrd_current(void)
{
    return (thrd_t)self();
}

/* Return nonzero if A and B are the same thread. */
int
thrd_equal(thrd_t a, thrd_t b)
{
    return a == b;
}

/* Wait for THR to end, and get its result. */
int
thrd_join(thrd_t thr, int *res)
{
    struct thread *t = (struct thread *)thr;
    if (!t || (t->state & DETACHED))
        return thrd_error;
    if (!__XBOX_SUCCESS(NtWaitForSingleObject(t->done, 0, NULL)))
        return thrd_error;
    if (res)
        *res = t->res;
    free_thread(t);
    return thrd_success;
}

/* Let THR free its state when it ends. */
int
thrd_detach(thrd_t thr)
{
    struct thread *t = (struct thread *)thr;
    if (!t)
        return thrd_error;
    if (__atomic_fetch_or(&t->state, DETACHED, __ATOMIC_ACQ_REL) & DONE)
        free_thread(t);
    return thrd_success;
}

/* End the current thread with the result RES. */
void
thrd_exit(int res)
{
    struct thread *t = self();
    t->res = res;
    finish(t);
    PsTerminateSystemThread(0);
}

/* A kernel wait time for the duration TS: negative 100 ns units. */
static int64_t
interval_of(const struct timespec *ts)
{
    if (ts->tv_sec < 0 || (ts->tv_sec == 0 && ts->tv_nsec <= 0))
        return 0;
    return -((int64_t)ts->tv_sec * 10000000LL + (ts->tv_nsec + 99) / 100);
}

/* A kernel wait time until the absolute TIME_UTC time TS. */
static int64_t
interval_until(const struct timespec *ts)
{
    struct timespec now, d;
    timespec_get(&now, TIME_UTC);
    d.tv_sec = ts->tv_sec - now.tv_sec;
    d.tv_nsec = ts->tv_nsec - now.tv_nsec;
    if (d.tv_nsec < 0) {
        d.tv_nsec += 1000000000;
        d.tv_sec--;
    }
    return interval_of(&d);
}

/* Wait for the time DURATION. */
int
thrd_sleep(const struct timespec *duration, struct timespec *remaining)
{
    int64_t interval = interval_of(duration);
    KeDelayExecutionThread(0, 0, &interval);
    if (remaining)
        remaining->tv_sec = remaining->tv_nsec = 0;
    return 0;
}

/* Let the other threads run. */
void
thrd_yield(void)
{
    NtYieldExecution();
}

/* --- Mutexes: kernel mutants, which a thread may take again --- */

/* Make a mutex. */
int
mtx_init(mtx_t *mtx, int type)
{
    (void)type;
    mtx->__sem = 0;
    return __xbox_mutex_of((__xbox_handle volatile *)&mtx->__sem) ? thrd_success : thrd_error;
}

/* Take the mutex; wait for at most *TIMEOUT (NULL: no limit). */
static int
request(mtx_t *mtx, int64_t *timeout)
{
    __xbox_handle m = __xbox_mutex_of((__xbox_handle volatile *)&mtx->__sem);
    if (!m)
        return thrd_error;
    __xbox_status s = NtWaitForSingleObject(m, 0, timeout);
    return s == 0                    ? thrd_success
        : s == __XBOX_STATUS_TIMEOUT ? (*timeout ? thrd_timedout : thrd_busy)
                                     : thrd_error;
}

/* Take the mutex; wait while another thread holds it. */
int
mtx_lock(mtx_t *mtx)
{
    return request(mtx, NULL);
}

/* Take the mutex if no other thread holds it. */
int
mtx_trylock(mtx_t *mtx)
{
    int64_t now = 0;
    return request(mtx, &now);
}

/* Take the mutex; wait until the absolute TIME_UTC time TS. */
int
mtx_timedlock(mtx_t * __restrict mtx, const struct timespec * __restrict ts)
{
    int64_t interval = interval_until(ts);
    int     r = request(mtx, &interval);
    return r == thrd_busy ? thrd_timedout : r;
}

/* Release the mutex. */
int
mtx_unlock(mtx_t *mtx)
{
    return mtx->__sem && __XBOX_SUCCESS(NtReleaseMutant((__xbox_handle)mtx->__sem, NULL))
        ? thrd_success
        : thrd_error;
}

/* Free the mutex. */
void
mtx_destroy(mtx_t *mtx)
{
    if (mtx->__sem)
        NtClose((__xbox_handle)mtx->__sem);
    mtx->__sem = 0;
}

/* --- Condition variables: a queue of waiting threads, each woken by its
   own event --- */

struct waiter {
    struct waiter *next;
    __xbox_handle  ev;
    int            queued;
};

/* Make a condition variable. */
int
cnd_init(cnd_t *cond)
{
    cond->__lock = 0;
    cond->__head = cond->__tail = NULL;
    return __xbox_mutex_of((__xbox_handle volatile *)&cond->__lock) ? thrd_success : thrd_error;
}

/* Wake the first waiting thread, or all of them. */
static int
wake(cnd_t *cond, int all)
{
    __xbox_handle lock = __xbox_mutex_of((__xbox_handle volatile *)&cond->__lock);
    if (!lock)
        return thrd_error;
    NtWaitForSingleObject(lock, 0, NULL);
    struct waiter *w;
    while ((w = cond->__head) != NULL) {
        cond->__head = w->next;
        w->queued = 0;
        NtSetEvent(w->ev, NULL);
        if (!all)
            break;
    }
    if (!cond->__head)
        cond->__tail = NULL;
    NtReleaseMutant(lock, NULL);
    return thrd_success;
}

/* Wake one waiting thread. */
int
cnd_signal(cnd_t *cond)
{
    return wake(cond, 0);
}

/* Wake all waiting threads. */
int
cnd_broadcast(cnd_t *cond)
{
    return wake(cond, 1);
}

/* Release MTX, wait for a wake (until TS if not NULL), take MTX again. */
static int
wait_for(cnd_t *cond, mtx_t *mtx, const struct timespec *ts)
{
    struct thread *t = self();
    __xbox_handle  lock = __xbox_mutex_of((__xbox_handle volatile *)&cond->__lock);
    if (!lock
        || (!t->wait && !__XBOX_SUCCESS(NtCreateEvent(&t->wait, NULL, SYNCHRONIZATION_EVENT, 0))))
        return thrd_error;
    struct waiter w = { NULL, t->wait, 1 };

    NtWaitForSingleObject(lock, 0, NULL);
    if (cond->__tail)
        ((struct waiter *)cond->__tail)->next = &w;
    else
        cond->__head = &w;
    cond->__tail = &w;
    NtReleaseMutant(lock, NULL);

    mtx_unlock(mtx);
    int64_t interval = ts ? interval_until(ts) : 0;
    NtWaitForSingleObject(w.ev, 0, ts ? &interval : NULL);

    /* Still queued: the time ran out before a wake. */
    NtWaitForSingleObject(lock, 0, NULL);
    int timedout = w.queued;
    if (w.queued) {
        struct waiter *prev = NULL;
        for (struct waiter *p = cond->__head; p; prev = p, p = p->next)
            if (p == &w) {
                if (prev)
                    prev->next = w.next;
                else
                    cond->__head = w.next;
                if (cond->__tail == &w)
                    cond->__tail = prev;
                break;
            }
    } else if (ts) {
        /* Woken after the time ran out: take the event's signal, so that
           the next wait does not end at once. */
        int64_t now = 0;
        NtWaitForSingleObject(w.ev, 0, &now);
    }
    NtReleaseMutant(lock, NULL);
    mtx_lock(mtx);
    return timedout ? thrd_timedout : thrd_success;
}

/* Wait on COND. */
int
cnd_wait(cnd_t *cond, mtx_t *mtx)
{
    return wait_for(cond, mtx, NULL);
}

/* Wait on COND until the absolute TIME_UTC time TS. */
int
cnd_timedwait(cnd_t * __restrict cond, mtx_t * __restrict mtx,
              const struct timespec * __restrict ts)
{
    return wait_for(cond, mtx, ts);
}

/* Free the condition variable. */
void
cnd_destroy(cnd_t *cond)
{
    if (cond->__lock)
        NtClose((__xbox_handle)cond->__lock);
    cond->__lock = 0;
}
