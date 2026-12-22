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
 * POSIX threads (pthread.h) for 16-bit and 32-bit DOS, and sched_yield.
 *
 * The threads are cooperative. Each thread has its own stack, from
 * malloc. A function that waits gives the processor to the next thread
 * in the ring (__msdos_switch in switch.S), until the condition it waits
 * for is true. When no other thread can run, it gives the rest of the
 * time slice to the DPMI host or the multitasker (INT 2Fh, AX=1680h).
 * errno is one variable for all threads, so the functions that wait keep
 * its value across a switch.
 */

#define _DEFAULT_SOURCE
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "local-msdos.h"
#ifdef __OS2__
/* 16-bit OS/2 uses these threads too (libos/os2/meson.build). */
#include "../os2/local-os2.h"
#endif

/* The number of signal handlers that ran (int21c.c, dpmi/int21.c). */
extern volatile unsigned __msdos_sig_count;
/* The thread switch that the sleep calls use (nanosleep.c). */
extern void              (*__msdos_yield_hook)(void);
#ifndef __DPMI__
/* The innermost SjLj function context of the running thread, for the
   C++ unwinder (unwindtop.c). Each thread has its own list. */
extern uintptr_t __msdos_unwind_top;
#endif

#ifdef __DPMI__
/* The stack of a new thread when the attributes give no size. */
#define DEFAULT_STACK (64 * 1024)
#elif defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__)
/* 16-bit DOS with far data: each stack is a segment from the far heap. C++
   code with exceptions, built without optimization, needs more than 8 KiB. */
#define DEFAULT_STACK (16 * 1024)
#else
/* 16-bit DOS: with near data the stacks are in DGROUP with the data. */
#define DEFAULT_STACK (8 * 1024)
#endif
#if !defined(__DPMI__) && (defined(__COMPACT__) || defined(__LARGE__) || defined(__HUGE__))
#define FAR_DATA 1
/* The segment and the offset of a far pointer. A cast to an integer in
   the huge model gives the linear address, so these go through __far. */
#define SEG_OF(p) ((uint16_t)((uint32_t)(void __far *)(p) >> 16))
#define OFF_OF(p) ((uint16_t)(uint32_t)(void __far *)(p))
/* The word at the segment s and the offset o. */
#define FAR_WORD(s, o) (*(uint16_t __far *)(((uint32_t)(s) << 16) | (uint16_t)(o)))
#endif

#if defined(FAR_DATA) && defined(__OS2__)
/* Returns a thread stack of size bytes (at most 0xfff0) at offset 0 of a
   segment of its own (DosAllocSeg), or NULL. */
static void *
stack_alloc(size_t size)
{
    __os2_word sel;
    if (DosAllocSeg((__os2_word)size, &sel, 0))
        return NULL;
    return (void *)(char __far *)((uint32_t)sel << 16);
}

/* Gives the segment of a thread stack back to OS/2. */
static void
stack_free(void *stack)
{
    if (stack)
        DosFreeSeg(SEG_OF(stack));
}
#elif defined(FAR_DATA) && !defined(__WINDOWS__)
#include "local-msdos.h"

/* Returns a thread stack of size bytes (at most 0xfff0) at offset 0 of a
   DOS memory block of its own, or NULL. malloc has one segment of heap
   in the compact and large models: it would give few stacks. */
static void *
stack_alloc(size_t size)
{
    uint16_t seg = __msdos_alloc_paras((uint16_t)((size + 15) >> 4));
    return seg ? (void *)(char __far *)((uint32_t)seg << 16) : NULL;
}

/* Gives the DOS memory block of a thread stack back to DOS. */
static void
stack_free(void *stack)
{
    if (stack) {
        struct __msdos_regs r = { .ax = 0x4900, .es = SEG_OF(stack) };
        __msdos_int21(&r);
    }
}
#else
#define stack_alloc malloc
#define stack_free  free
#endif
/* The highest priority of SCHED_FIFO and SCHED_RR. */
#define PRIO_MAX_RT 32

/* One thread. The main thread has a static record; each other thread has
   a record from malloc. All threads that are not finished are in a ring,
   in the order that they run. */
struct __msdos_thread {
    struct __msdos_thread    *next;  /* the next thread in the ring */
    void                     *sp;    /* the saved stack pointer, while it does not run */
    void                     *stack; /* the stack from malloc (NULL for the main thread) */
    void                     *(*start)(void *);
    void                     *arg;
    void                     *result;
    int                       done;         /* the thread has ended */
    int                       detached;     /* release the record when the thread ends */
    int                       cancel_off;   /* PTHREAD_CANCEL_DISABLE */
    int                       cancel_async; /* PTHREAD_CANCEL_ASYNCHRONOUS */
    int                       cancel_req;   /* pthread_cancel was called */
    int                       policy;       /* a SCHED_ value, kept only */
    struct sched_param        param;
    struct __pthread_cleanup *cleanup; /* the last pthread_cleanup_push */
    jmp_buf                   exit;    /* pthread_exit jumps here */
    const void               *values[PTHREAD_KEYS_MAX];
    struct dtor              *dtors; /* the C++ thread_local destructors, last first */
#ifndef __DPMI__
    uintptr_t unwind_top; /* __msdos_unwind_top, while it does not run */
#endif
};

/* A destructor of a C++ thread_local object (__cxa_thread_atexit_impl). */
struct dtor {
    struct dtor *next;
    void         (*fn)(void *);
    void        *obj;
};

/* Saves the registers and the stack pointer of this thread in *save_sp,
   and continues the thread of new_sp (switch.S, dpmi/switch.S). With far
   data, the stack pointer has the stack segment too. */
void                          __msdos_switch(void **save_sp, void *new_sp);

static struct __msdos_thread  main_thread = { .next = &main_thread };
static struct __msdos_thread *current = &main_thread;
/* A thread that has ended and whose stack the next thread releases. */
static struct __msdos_thread *zombie;
static unsigned char          key_used[PTHREAD_KEYS_MAX];
static void                   (*key_destructor[PTHREAD_KEYS_MAX])(void *);

/* Gives the rest of the time slice to the DPMI host (INT 2Fh, AX=1680h).
   DOSBox, Windows and OS/2 then run other work; plain DOS ignores it.
   16-bit OS/2 programs sleep for one clock tick (DosSleep). */
static void
idle(void)
{
#ifdef __OS2__
    DosSleep(1);
    return;
#endif
#ifdef __MSDOS_KERNEL
    /* The other processes of a process kernel session first. */
    __msdos_kernel_yield();
#endif
    unsigned ax = 0x1680;
    /* AL is 0 when the host takes the call, so AX changes. */
    __asm__ volatile("int $0x2f" : "+a"(ax) : : "memory", "cc");
}

/* Releases the stack of a thread that ended, once no thread runs on it. */
static void
reap(void)
{
    struct __msdos_thread *z = zombie;
    if (z) {
        zombie = NULL;
        stack_free(z->stack);
        z->stack = NULL;
        if (z->detached)
            free(z);
    }
}

/* Makes to the current thread and continues it. With from, saves the
   state of the thread from; without, the thread from has ended. */
static void
switch_to(struct __msdos_thread *from, struct __msdos_thread *to)
{
    void *unused;
#ifndef __DPMI__
    if (from)
        from->unwind_top = __msdos_unwind_top;
    __msdos_unwind_top = to->unwind_top;
#endif
    current = to;
    __msdos_switch(from ? &from->sp : &unused, to->sp);
}

/* Gives the processor to the next thread in the ring, and keeps errno.
   With no other thread, gives the time slice to the host. */
static void
switch_next(void)
{
    struct __msdos_thread *from = current, *to = from->next;
    int                    saved = errno;
    if (to == from) {
        idle();
    } else {
        switch_to(from, to);
        reap();
        if (from->cancel_async)
            pthread_testcancel();
    }
    errno = saved;
}

/* The thread switch: switch_next once pthread_create has made a thread.
   Before that, only the current thread can run, and a program that does
   not make threads does not link the switch and the code for the end of
   a thread. */
static void (*run_next)(void);

/* Lets the other threads run, or gives the time slice to the host when
   there are no other threads. */
static void
yield(void)
{
    if (run_next)
        run_next();
    else
        idle();
}

/* Ends the current thread with PTHREAD_CANCELED: pthread_exit, set by
   pthread_cancel, which alone makes a cancel request. */
static void (*cancel_exit)(void *);

/* yield for the sleep calls of nanosleep.c. The sleep calls are
   cancellation points. */
static void
yield_hook(void)
{
    yield();
    pthread_testcancel();
}

/* Tells if the time abstime (CLOCK_REALTIME) has passed. */
static int
passed(const struct timespec *abstime)
{
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    return now.tv_sec > abstime->tv_sec
        || (now.tv_sec == abstime->tv_sec && now.tv_nsec >= abstime->tv_nsec);
}

/* Calls the key destructors for the values of thread t. */
static void
run_destructors(struct __msdos_thread *t)
{
    int round, k, again = 1;
    for (round = 0; again && round < PTHREAD_DESTRUCTOR_ITERATIONS; round++) {
        again = 0;
        for (k = 0; k < PTHREAD_KEYS_MAX; k++) {
            void *v = (void *)t->values[k];
            if (key_used[k] && key_destructor[k] && v) {
                t->values[k] = NULL;
                key_destructor[k](v);
                again = 1;
            }
        }
    }
}

/* Calls the C++ thread_local destructors of thread t, the last one
   registered first. A destructor can register more. */
static void
run_dtors(struct __msdos_thread *t)
{
    struct dtor *d;
    while ((d = t->dtors) != NULL) {
        t->dtors = d->next;
        d->fn(d->obj);
        free(d);
    }
}

/* Calls the main thread's thread_local destructors when the program
   ends. */
static void
main_dtors(void)
{
    run_dtors(&main_thread);
}

/* Registers the destructor of a C++ thread_local object of the current
   thread. It runs when the thread ends, before the key destructors (or
   when the program ends, for the main thread). */
int __cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso);

int
__cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso)
{
    static int   registered;
    struct dtor *d = malloc(sizeof *d);
    (void)dso;
    if (!d)
        return -1;
    if (current == &main_thread && !registered) {
        registered = 1;
        atexit(main_dtors);
    }
    d->fn = fn;
    d->obj = obj;
    d->next = current->dtors;
    current->dtors = d;
    return 0;
}

/* Takes the current thread out of the ring and runs the next one. The
   next thread releases the stack. Does not return. */
static __attribute__((noreturn)) void
finish(void)
{
    struct __msdos_thread *t = current, *p = t;
    while (p->next != t)
        p = p->next;
    p->next = t->next;
    t->done = 1;
    zombie = t;
    switch_to(NULL, t->next);
    __builtin_unreachable();
}

/* The first function of each new thread, on its own stack. */
static __attribute__((noreturn, used)) void
thread_entry(void)
{
    struct __msdos_thread *t = current;
    reap();
    if (setjmp(t->exit) == 0)
        t->result = t->start(t->arg);
    run_dtors(t);
    run_destructors(t);
    finish();
}

/* Tells if t is the record of a thread that is not released. */
static int
known(struct __msdos_thread *t)
{
    struct __msdos_thread *p = &main_thread;
    if (!t)
        return 0;
    if (t->done)
        return 1;
    do {
        if (p == t)
            return 1;
        p = p->next;
    } while (p != &main_thread);
    return 0;
}

/* Sets the attributes to their defaults: joinable, default stack. */
int
pthread_attr_init(pthread_attr_t *attr)
{
    attr->__detach = PTHREAD_CREATE_JOINABLE;
    attr->__stacksize = 0;
    attr->__stacktop = NULL;
    attr->__guardsize = 0;
    attr->__scope = PTHREAD_SCOPE_PROCESS;
    attr->__inherit = PTHREAD_INHERIT_SCHED;
    attr->__policy = SCHED_OTHER;
    attr->__param.sched_priority = 0;
    return 0;
}

/* Releases the attributes. They hold nothing. */
int
pthread_attr_destroy(pthread_attr_t *attr)
{
    (void)attr;
    return 0;
}

/* Sets whether a new thread is joinable or detached. */
int
pthread_attr_setdetachstate(pthread_attr_t *attr, int state)
{
    if (state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
        return EINVAL;
    attr->__detach = state;
    return 0;
}

/* Gives whether a new thread is joinable or detached. */
int
pthread_attr_getdetachstate(const pthread_attr_t *attr, int *state)
{
    *state = attr->__detach;
    return 0;
}

/* Sets the stack size of a new thread. */
int
pthread_attr_setstacksize(pthread_attr_t *attr, size_t size)
{
    if (size < PTHREAD_STACK_MIN)
        return EINVAL;
    attr->__stacksize = size;
    return 0;
}

/* Gives the stack size of a new thread. */
int
pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *size)
{
    *size = attr->__stacksize ? attr->__stacksize : DEFAULT_STACK;
    return 0;
}

/* Sets the stack of a new thread to a stack of the program. As on most
   systems, addr is the top of the stack (the stack grows down). The
   stack size of the attributes gives the size of that stack. */
int
pthread_attr_setstackaddr(pthread_attr_t *attr, void *addr)
{
    attr->__stacktop = addr;
    return 0;
}

/* Gives the top of the stack that pthread_attr_setstackaddr set. */
int
pthread_attr_getstackaddr(const pthread_attr_t *attr, void **addr)
{
    *addr = attr->__stacktop;
    return 0;
}

/* Sets the stack of a new thread to the size bytes at addr. */
int
pthread_attr_setstack(pthread_attr_t *attr, void *addr, size_t size)
{
    if (size < PTHREAD_STACK_MIN)
        return EINVAL;
    attr->__stacktop = (char *)addr + size;
    attr->__stacksize = size;
    return 0;
}

/* Gives the start and the size of the stack that pthread_attr_setstack
   set. */
int
pthread_attr_getstack(const pthread_attr_t *attr, void **addr, size_t *size)
{
    pthread_attr_getstacksize(attr, size);
    *addr = attr->__stacktop ? (char *)attr->__stacktop - *size : NULL;
    return 0;
}

/* Sets the size of the guard area. DOS has no guard pages, so the value
   is kept only. */
int
pthread_attr_setguardsize(pthread_attr_t *attr, size_t size)
{
    attr->__guardsize = size;
    return 0;
}

/* Gives the size of the guard area. */
int
pthread_attr_getguardsize(const pthread_attr_t *attr, size_t *size)
{
    *size = attr->__guardsize;
    return 0;
}

/* Sets the contention scope. The two scopes are the same here. */
int
pthread_attr_setscope(pthread_attr_t *attr, int scope)
{
    if (scope != PTHREAD_SCOPE_SYSTEM && scope != PTHREAD_SCOPE_PROCESS)
        return EINVAL;
    attr->__scope = scope;
    return 0;
}

/* Gives the contention scope. */
int
pthread_attr_getscope(const pthread_attr_t *attr, int *scope)
{
    *scope = attr->__scope;
    return 0;
}

/* Sets whether a new thread takes the scheduling attributes of its
   creator or of the attributes. */
int
pthread_attr_setinheritsched(pthread_attr_t *attr, int inherit)
{
    if (inherit != PTHREAD_INHERIT_SCHED && inherit != PTHREAD_EXPLICIT_SCHED)
        return EINVAL;
    attr->__inherit = inherit;
    return 0;
}

/* Gives whether a new thread takes the scheduling attributes of its
   creator. */
int
pthread_attr_getinheritsched(const pthread_attr_t *attr, int *inherit)
{
    *inherit = attr->__inherit;
    return 0;
}

/* Tells if param is a good priority for the policy. */
static int
good_param(int policy, const struct sched_param *param)
{
    int min = sched_get_priority_min(policy);
    return min >= 0 && param->sched_priority >= min
        && param->sched_priority <= sched_get_priority_max(policy);
}

/* Sets the scheduling policy of a new thread. */
int
pthread_attr_setschedpolicy(pthread_attr_t *attr, int policy)
{
    if (sched_get_priority_min(policy) < 0)
        return EINVAL;
    attr->__policy = policy;
    return 0;
}

/* Gives the scheduling policy of a new thread. */
int
pthread_attr_getschedpolicy(const pthread_attr_t *attr, int *policy)
{
    *policy = attr->__policy;
    return 0;
}

/* Sets the priority of a new thread. */
int
pthread_attr_setschedparam(pthread_attr_t *attr, const struct sched_param *param)
{
    attr->__param = *param;
    return 0;
}

/* Gives the priority of a new thread. */
int
pthread_attr_getschedparam(const pthread_attr_t *attr, struct sched_param *param)
{
    *param = attr->__param;
    return 0;
}

/* Makes the first stack frame of a new thread in the size bytes at base,
   and gives the stack pointer for __msdos_switch. The frame starts the
   thread in thread_entry. */
static void *
make_frame(char *base, size_t size)
{
#ifdef __DPMI__
    /* The frame that __msdos_switch pops: EDI, ESI, EBX, EBP, then the
       return address thread_entry. Above it, a return address of 0, so
       that thread_entry starts with a stack aligned to 16 bytes. */
    uint32_t *sp = (uint32_t *)((uintptr_t)(base + size) & ~(uintptr_t)15);
    *--sp = 0;
    *--sp = (uint32_t)(uintptr_t)thread_entry;
    *--sp = 0;
    *--sp = 0;
    *--sp = 0;
    *--sp = 0;
    return sp;
#else
    /* The frame that __msdos_switch (switch.S) pops: DI, SI, BP, then the
       return address thread_entry: an offset, or with far code an offset
       and a segment. Above it, a return address of 0. */
    uint16_t frame[6];
    int      n = 0;
#if defined(__MEDIUM__) || defined(__LARGE__) || defined(__HUGE__)
    uint32_t entry = (uint32_t)thread_entry;
    frame[n++] = 0;
    frame[n++] = (uint16_t)(entry >> 16);
    frame[n++] = (uint16_t)entry;
#else
    frame[n++] = 0;
    frame[n++] = (uint16_t)(uintptr_t)thread_entry;
#endif
    frame[n++] = 0;
    frame[n++] = 0;
    frame[n++] = 0;
#ifdef FAR_DATA
    {
        /* The stack pointer is SS:SP, with the segment of base, so that
           pointers to the stack and to base compare as the same object.
           If the stack does not fit after the offset of base, the
           segment starts at base. The words go in through the segment
           and the offset: the huge model would change a pointer that
           points below offset 0 of its segment. */
        uint16_t ss = SEG_OF(base), off = OFF_OF(base);
        if ((uint32_t)off + size > 0xfff0) {
            ss += off >> 4;
            off &= 15;
        }
        off = (uint16_t)(off + size) & ~1u;
        uint32_t raw;
        void    *sp;
        int      i;
        for (i = 0; i < n; i++) {
            off -= 2;
            FAR_WORD(ss, off) = frame[i];
        }
        raw = ((uint32_t)ss << 16) | off;
        memcpy(&sp, &raw, sizeof raw);
        return sp;
    }
#else
    {
        uint16_t *sp = (uint16_t *)((uintptr_t)(base + size) & ~(uintptr_t)1);
        int       i;
        for (i = 0; i < n; i++)
            *--sp = frame[i];
        return sp;
    }
#endif
#endif
}

/* Makes a thread that runs start(arg). It goes into the ring after the
   current thread, and starts when the current thread waits. */
int
pthread_create(pthread_t *thread, const pthread_attr_t *attr, void *(*start)(void *), void *arg)
{
    size_t                 size = attr && attr->__stacksize ? attr->__stacksize : DEFAULT_STACK;
    char                  *base;
    struct __msdos_thread *t;
    if (attr && attr->__inherit == PTHREAD_EXPLICIT_SCHED
        && !good_param(attr->__policy, &attr->__param))
        return EINVAL;
    t = calloc(1, sizeof *t);
    if (!t)
        return EAGAIN;
#ifdef FAR_DATA
    /* A stack segment has at most 64 KiB. */
    if (size > 0xfff0)
        size = 0xfff0;
#endif
    if (attr && attr->__stacktop) {
        base = (char *)attr->__stacktop - size;
    } else {
        size = (size + 15) & ~(size_t)15;
        t->stack = stack_alloc(size);
        if (!t->stack) {
            free(t);
            return EAGAIN;
        }
        base = t->stack;
    }
    if (attr && attr->__inherit == PTHREAD_EXPLICIT_SCHED) {
        t->policy = attr->__policy;
        t->param = attr->__param;
    } else {
        t->policy = current->policy;
        t->param = current->param;
    }
    t->start = start;
    t->arg = arg;
    t->detached = attr && attr->__detach == PTHREAD_CREATE_DETACHED;
    t->sp = make_frame(base, size);
    __msdos_yield_hook = yield_hook;
    run_next = switch_next;
    t->next = current->next;
    current->next = t;
    *thread = t;
    return 0;
}

/* Waits until the thread ends, gives its result and releases it. */
int
pthread_join(pthread_t thread, void **result)
{
    if (!known(thread) || thread->detached)
        return EINVAL;
    if (thread == current)
        return EDEADLK;
    pthread_testcancel();
    while (!thread->done) {
        yield();
        pthread_testcancel();
    }
    if (zombie == thread)
        reap();
    if (result)
        *result = thread->result;
    stack_free(thread->stack);
    free(thread);
    return 0;
}

/* Lets the thread release itself when it ends. */
int
pthread_detach(pthread_t thread)
{
    if (!known(thread) || thread->detached)
        return EINVAL;
    if (thread->done) {
        if (zombie == thread)
            reap();
        stack_free(thread->stack);
        free(thread);
        return 0;
    }
    thread->detached = 1;
    return 0;
}

/* Ends the current thread. In the main thread, waits for the other
   threads, then ends the program. */
void
pthread_exit(void *result)
{
    struct __pthread_cleanup *c;
    /* A cleanup handler can wait; it is not cancelled again. */
    current->cancel_off = 1;
    current->cancel_async = 0;
    while ((c = current->cleanup) != NULL) {
        current->cleanup = c->__prev;
        c->__fn(c->__arg);
    }
    if (current == &main_thread) {
        while (main_thread.next != &main_thread)
            yield();
        run_destructors(&main_thread);
        exit(0);
    }
    current->result = result;
    longjmp(current->exit, 1);
}

/* Gives the current thread. */
pthread_t
pthread_self(void)
{
    return current;
}

/* Asks the thread to stop. The thread stops at its next cancellation
   point, or at once in the current thread with asynchronous
   cancellation. */
int
pthread_cancel(pthread_t thread)
{
    if (!known(thread) || thread->done)
        return ESRCH;
    cancel_exit = pthread_exit;
    thread->cancel_req = 1;
    if (thread == current && thread->cancel_async)
        pthread_testcancel();
    return 0;
}

/* Enables or disables the cancellation of the current thread. */
int
pthread_setcancelstate(int state, int *oldstate)
{
    if (state != PTHREAD_CANCEL_ENABLE && state != PTHREAD_CANCEL_DISABLE)
        return EINVAL;
    if (oldstate)
        *oldstate = current->cancel_off;
    current->cancel_off = state;
    return 0;
}

/* Sets deferred or asynchronous cancellation for the current thread. */
int
pthread_setcanceltype(int type, int *oldtype)
{
    if (type != PTHREAD_CANCEL_DEFERRED && type != PTHREAD_CANCEL_ASYNCHRONOUS)
        return EINVAL;
    if (oldtype)
        *oldtype = current->cancel_async;
    current->cancel_async = type;
    if (type == PTHREAD_CANCEL_ASYNCHRONOUS)
        pthread_testcancel();
    return 0;
}

/* A cancellation point: ends the current thread with PTHREAD_CANCELED
   if a thread cancelled it and cancellation is enabled. */
void
pthread_testcancel(void)
{
    if (current->cancel_req && !current->cancel_off)
        cancel_exit(PTHREAD_CANCELED);
}

/* Puts a cleanup handler on the stack of handlers of the current thread
   (the pthread_cleanup_push macro). */
void
__pthread_cleanup_push(struct __pthread_cleanup *c, void (*fn)(void *), void *arg)
{
    c->__fn = fn;
    c->__arg = arg;
    c->__prev = current->cleanup;
    current->cleanup = c;
}

/* Takes the last cleanup handler off the stack, and calls it if execute
   is not 0 (the pthread_cleanup_pop macro). */
void
__pthread_cleanup_pop(struct __pthread_cleanup *c, int execute)
{
    current->cleanup = c->__prev;
    if (execute)
        c->__fn(c->__arg);
}

/* Gives the scheduling policy and the priority of a thread. */
int
pthread_getschedparam(pthread_t thread, int *policy, struct sched_param *param)
{
    if (!known(thread))
        return ESRCH;
    *policy = thread->policy;
    *param = thread->param;
    return 0;
}

/* Sets the scheduling policy and the priority of a thread. They are kept
   only: all threads run in the same ring. */
int
pthread_setschedparam(pthread_t thread, int policy, const struct sched_param *param)
{
    if (!known(thread))
        return ESRCH;
    if (!good_param(policy, param))
        return EINVAL;
    thread->policy = policy;
    thread->param = *param;
    return 0;
}

/* The concurrency level that pthread_setconcurrency set. */
static int concurrency;

/* Gives the concurrency level. */
int
pthread_getconcurrency(void)
{
    return concurrency;
}

/* Sets the concurrency level. It is a hint only. */
int
pthread_setconcurrency(int level)
{
    if (level < 0)
        return EINVAL;
    concurrency = level;
    return 0;
}

/* Registers the fork handlers. fork always fails on DOS, so the handlers
   never run. */
int
pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
    (void)prepare;
    (void)parent;
    (void)child;
    return 0;
}

/* Tells if two threads are the same. */
int
pthread_equal(pthread_t a, pthread_t b)
{
    return a == b;
}

/* Sets the attributes of a mutex to their default: a normal mutex. */
int
pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    attr->__type = PTHREAD_MUTEX_DEFAULT;
    attr->__protocol = PTHREAD_PRIO_NONE;
    attr->__prioceiling = 0;
    attr->__pshared = PTHREAD_PROCESS_PRIVATE;
    return 0;
}

/* Releases the attributes of a mutex. They hold nothing. */
int
pthread_mutexattr_destroy(pthread_mutexattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Sets the type of a mutex: normal, recursive or error checking. */
int
pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
    if (type < PTHREAD_MUTEX_NORMAL || type > PTHREAD_MUTEX_ERRORCHECK)
        return EINVAL;
    attr->__type = type;
    return 0;
}

/* Gives the type of a mutex. */
int
pthread_mutexattr_gettype(const pthread_mutexattr_t *attr, int *type)
{
    *type = attr->__type;
    return 0;
}

/* Sets the priority protocol of a mutex. It is kept only. */
int
pthread_mutexattr_setprotocol(pthread_mutexattr_t *attr, int protocol)
{
    if (protocol < PTHREAD_PRIO_NONE || protocol > PTHREAD_PRIO_PROTECT)
        return EINVAL;
    attr->__protocol = protocol;
    return 0;
}

/* Gives the priority protocol of a mutex. */
int
pthread_mutexattr_getprotocol(const pthread_mutexattr_t *attr, int *protocol)
{
    *protocol = attr->__protocol;
    return 0;
}

/* Sets the priority ceiling of a mutex. It is kept only. */
int
pthread_mutexattr_setprioceiling(pthread_mutexattr_t *attr, int prioceiling)
{
    if (prioceiling < 0 || prioceiling > PRIO_MAX_RT)
        return EINVAL;
    attr->__prioceiling = prioceiling;
    return 0;
}

/* Gives the priority ceiling of a mutex. */
int
pthread_mutexattr_getprioceiling(const pthread_mutexattr_t *attr, int *prioceiling)
{
    *prioceiling = attr->__prioceiling;
    return 0;
}

/* Sets whether other processes can use the mutex. DOS runs one process
   at a time, so the two values work the same. */
int
pthread_mutexattr_setpshared(pthread_mutexattr_t *attr, int pshared)
{
    if (pshared != PTHREAD_PROCESS_PRIVATE && pshared != PTHREAD_PROCESS_SHARED)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Gives whether other processes can use the mutex. */
int
pthread_mutexattr_getpshared(const pthread_mutexattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Makes an unlocked mutex. */
int
pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
    mutex->__type = attr ? attr->__type : PTHREAD_MUTEX_DEFAULT;
    mutex->__count = 0;
    mutex->__owner = NULL;
    mutex->__prioceiling = attr ? attr->__prioceiling : 0;
    return 0;
}

/* Releases a mutex. It must not be locked. */
int
pthread_mutex_destroy(pthread_mutex_t *mutex)
{
    return mutex->__owner ? EBUSY : 0;
}

/* Locks the mutex if no thread has it, or again if it is recursive and
   the current thread has it. Gives EBUSY when another thread has it. */
int
pthread_mutex_trylock(pthread_mutex_t *mutex)
{
    if (!mutex->__owner) {
        mutex->__owner = current;
        mutex->__count = 1;
        return 0;
    }
    if (mutex->__owner == current) {
        if (mutex->__type == PTHREAD_MUTEX_RECURSIVE) {
            mutex->__count++;
            return 0;
        }
        if (mutex->__type == PTHREAD_MUTEX_ERRORCHECK)
            return EDEADLK;
    }
    return EBUSY;
}

/* Locks the mutex. While another thread has it, the other threads run. */
int
pthread_mutex_lock(pthread_mutex_t *mutex)
{
    int r;
    while ((r = pthread_mutex_trylock(mutex)) == EBUSY)
        yield();
    return r;
}

/* Locks the mutex, or gives ETIMEDOUT at the time abstime. */
int
pthread_mutex_timedlock(pthread_mutex_t *mutex, const struct timespec *abstime)
{
    int r;
    while ((r = pthread_mutex_trylock(mutex)) == EBUSY) {
        if (passed(abstime))
            return ETIMEDOUT;
        yield();
    }
    return r;
}

/* Unlocks the mutex. The current thread must have it. */
int
pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    if (mutex->__owner != current)
        return EPERM;
    if (--mutex->__count == 0)
        mutex->__owner = NULL;
    return 0;
}

/* Locks the mutex, sets its priority ceiling and unlocks it. Gives the
   old ceiling in *old. */
int
pthread_mutex_setprioceiling(pthread_mutex_t *mutex, int prioceiling, int *old)
{
    int r;
    if (prioceiling < 0 || prioceiling > PRIO_MAX_RT)
        return EINVAL;
    r = pthread_mutex_lock(mutex);
    if (r)
        return r;
    if (old)
        *old = mutex->__prioceiling;
    mutex->__prioceiling = prioceiling;
    return pthread_mutex_unlock(mutex);
}

/* Gives the priority ceiling of the mutex. */
int
pthread_mutex_getprioceiling(const pthread_mutex_t *mutex, int *prioceiling)
{
    *prioceiling = mutex->__prioceiling;
    return 0;
}

/* Sets the attributes of a condition variable to their defaults. */
int
pthread_condattr_init(pthread_condattr_t *attr)
{
    attr->__pshared = PTHREAD_PROCESS_PRIVATE;
    return 0;
}

/* Releases the attributes of a condition variable. */
int
pthread_condattr_destroy(pthread_condattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Sets whether other processes can use the condition variable. The two
   values work the same. */
int
pthread_condattr_setpshared(pthread_condattr_t *attr, int pshared)
{
    if (pshared != PTHREAD_PROCESS_PRIVATE && pshared != PTHREAD_PROCESS_SHARED)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Gives whether other processes can use the condition variable. */
int
pthread_condattr_getpshared(const pthread_condattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Makes a condition variable. */
int
pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
    (void)attr;
    cond->__seq = 0;
    return 0;
}

/* Releases a condition variable. It holds nothing. */
int
pthread_cond_destroy(pthread_cond_t *cond)
{
    (void)cond;
    return 0;
}

/* Tells if the current thread has a cancel request that it acts on. */
static int
cancelled(void)
{
    return current->cancel_req && !current->cancel_off;
}

/* Unlocks the mutex, waits for a signal or until expired(abstime) is
   true (when expired is not NULL), and locks the mutex again. The mutex
   keeps its lock count. A cancellation point: a cancelled thread locks
   the mutex again before its cleanup handlers run, as POSIX tells.
   pthread_cond_wait gives no expired function, so that it does not link
   the clock. */
static int
cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex, int (*expired)(const struct timespec *),
          const struct timespec *abstime)
{
    unsigned long seq = cond->__seq;
    unsigned      count = mutex->__count;
    int           r = 0;
    if (mutex->__owner != current)
        return EPERM;
    mutex->__owner = NULL;
    mutex->__count = 0;
    do {
        yield();
        if (cancelled())
            break;
        if (expired && cond->__seq == seq && expired(abstime)) {
            r = ETIMEDOUT;
            break;
        }
    } while (cond->__seq == seq);
    while (mutex->__owner)
        yield();
    mutex->__owner = current;
    mutex->__count = count;
    pthread_testcancel();
    return r;
}

/* Sets the attributes of a read-write lock to their defaults. */
int
pthread_rwlockattr_init(pthread_rwlockattr_t *attr)
{
    attr->__pshared = PTHREAD_PROCESS_PRIVATE;
    return 0;
}

/* Releases the attributes of a read-write lock. */
int
pthread_rwlockattr_destroy(pthread_rwlockattr_t *attr)
{
    (void)attr;
    return 0;
}

/* Sets whether other processes can use the lock. The two values work the
   same. */
int
pthread_rwlockattr_setpshared(pthread_rwlockattr_t *attr, int pshared)
{
    if (pshared != PTHREAD_PROCESS_PRIVATE && pshared != PTHREAD_PROCESS_SHARED)
        return EINVAL;
    attr->__pshared = pshared;
    return 0;
}

/* Gives whether other processes can use the lock. */
int
pthread_rwlockattr_getpshared(const pthread_rwlockattr_t *attr, int *pshared)
{
    *pshared = attr->__pshared;
    return 0;
}

/* Makes an unlocked read-write lock. */
int
pthread_rwlock_init(pthread_rwlock_t *rwlock, const pthread_rwlockattr_t *attr)
{
    (void)attr;
    rwlock->__readers = 0;
    rwlock->__writer = NULL;
    return 0;
}

/* Releases a read-write lock. It must not be locked. */
int
pthread_rwlock_destroy(pthread_rwlock_t *rwlock)
{
    return rwlock->__readers || rwlock->__writer ? EBUSY : 0;
}

/* Gets a read lock if no thread has the write lock. */
int
pthread_rwlock_tryrdlock(pthread_rwlock_t *rwlock)
{
    if (rwlock->__writer)
        return rwlock->__writer == current ? EDEADLK : EBUSY;
    rwlock->__readers++;
    return 0;
}

/* Gets the write lock if no thread has a lock. */
int
pthread_rwlock_trywrlock(pthread_rwlock_t *rwlock)
{
    if (rwlock->__writer == current)
        return EDEADLK;
    if (rwlock->__writer || rwlock->__readers)
        return EBUSY;
    rwlock->__writer = current;
    return 0;
}

/* Calls try until it does not give EBUSY. The other threads run while it
   waits. With abstime, gives ETIMEDOUT at that time. */
static int
rwlock_wait(pthread_rwlock_t *rwlock, int (*try)(pthread_rwlock_t *),
            const struct timespec *abstime)
{
    int r;
    while ((r = try(rwlock)) == EBUSY) {
        if (abstime && passed(abstime))
            return ETIMEDOUT;
        yield();
    }
    return r;
}

/* Gets a read lock. While a thread has the write lock, the other threads
   run. */
int
pthread_rwlock_rdlock(pthread_rwlock_t *rwlock)
{
    return rwlock_wait(rwlock, pthread_rwlock_tryrdlock, NULL);
}

/* Gets a read lock, or gives ETIMEDOUT at the time abstime. */
int
pthread_rwlock_timedrdlock(pthread_rwlock_t *rwlock, const struct timespec *abstime)
{
    return rwlock_wait(rwlock, pthread_rwlock_tryrdlock, abstime);
}

/* Gets the write lock. While other threads have a lock, they run. */
int
pthread_rwlock_wrlock(pthread_rwlock_t *rwlock)
{
    return rwlock_wait(rwlock, pthread_rwlock_trywrlock, NULL);
}

/* Gets the write lock, or gives ETIMEDOUT at the time abstime. */
int
pthread_rwlock_timedwrlock(pthread_rwlock_t *rwlock, const struct timespec *abstime)
{
    return rwlock_wait(rwlock, pthread_rwlock_trywrlock, abstime);
}

/* Releases the write lock of the current thread, or one read lock. */
int
pthread_rwlock_unlock(pthread_rwlock_t *rwlock)
{
    if (rwlock->__writer) {
        if (rwlock->__writer != current)
            return EPERM;
        rwlock->__writer = NULL;
        return 0;
    }
    if (!rwlock->__readers)
        return EPERM;
    rwlock->__readers--;
    return 0;
}

/* Waits for a signal. */
int
pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    return cond_wait(cond, mutex, NULL, NULL);
}

/* Waits for a signal, or gives ETIMEDOUT at the time abstime. */
int
pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *abstime)
{
    return cond_wait(cond, mutex, passed, abstime);
}

/* Wakes the threads that wait. A thread can wake without a signal, as
   POSIX allows, so a signal wakes all of them. */
int
pthread_cond_signal(pthread_cond_t *cond)
{
    cond->__seq++;
    return 0;
}

/* Wakes all threads that wait. */
int
pthread_cond_broadcast(pthread_cond_t *cond)
{
    cond->__seq++;
    return 0;
}

/* Makes a key for a value of each thread. */
int
pthread_key_create(pthread_key_t *key, void (*destructor)(void *))
{
    unsigned k;
    for (k = 0; k < PTHREAD_KEYS_MAX; k++) {
        if (!key_used[k]) {
            struct __msdos_thread *p = &main_thread;
            key_used[k] = 1;
            key_destructor[k] = destructor;
            do {
                p->values[k] = NULL;
                p = p->next;
            } while (p != &main_thread);
            *key = k;
            return 0;
        }
    }
    return EAGAIN;
}

/* Releases a key. The destructor does not run. */
int
pthread_key_delete(pthread_key_t key)
{
    if (key >= PTHREAD_KEYS_MAX || !key_used[key])
        return EINVAL;
    key_used[key] = 0;
    key_destructor[key] = NULL;
    return 0;
}

/* Gives the value of the key for the current thread. */
void *
pthread_getspecific(pthread_key_t key)
{
    return key < PTHREAD_KEYS_MAX ? (void *)current->values[key] : NULL;
}

/* Sets the value of the key for the current thread. */
int
pthread_setspecific(pthread_key_t key, const void *value)
{
    if (key >= PTHREAD_KEYS_MAX || !key_used[key])
        return EINVAL;
    current->values[key] = value;
    return 0;
}

/* Calls init one time. A thread that comes while another thread runs
   init waits until init returns. */
int
pthread_once(pthread_once_t *once, void (*init)(void))
{
    if (once->__done == 0) {
        once->__done = 1;
        init();
        once->__done = 2;
    }
    while (once->__done != 2)
        yield();
    return 0;
}

/* Lets the other threads run one time. */
int
sched_yield(void)
{
    yield();
    return 0;
}

/* The scheduling policy and the priority of the process. They are kept
   only: DOS runs one process. */
static int                proc_policy = SCHED_OTHER;
static struct sched_param proc_param;

/* Tells if pid is this process (0 or its process ID). Else sets errno to
   ESRCH. */
static int
this_process(pid_t pid)
{
    if (pid == 0 || pid == getpid())
        return 1;
    errno = ESRCH;
    return 0;
}

/* Gives the highest priority of the policy: 0 for SCHED_OTHER, 32 for
   SCHED_FIFO and SCHED_RR. */
int
sched_get_priority_max(int policy)
{
    if (policy == SCHED_OTHER)
        return 0;
    if (policy == SCHED_FIFO || policy == SCHED_RR)
        return PRIO_MAX_RT;
    errno = EINVAL;
    return -1;
}

/* Gives the lowest priority of the policy: 0 for SCHED_OTHER, 1 for
   SCHED_FIFO and SCHED_RR. */
int
sched_get_priority_min(int policy)
{
    if (policy == SCHED_OTHER)
        return 0;
    if (policy == SCHED_FIFO || policy == SCHED_RR)
        return 1;
    errno = EINVAL;
    return -1;
}

/* Gives the priority of the process. */
int
sched_getparam(pid_t pid, struct sched_param *param)
{
    if (!this_process(pid))
        return -1;
    *param = proc_param;
    return 0;
}

/* Sets the priority of the process. */
int
sched_setparam(pid_t pid, const struct sched_param *param)
{
    return sched_setscheduler(pid, proc_policy, param) < 0 ? -1 : 0;
}

/* Gives the scheduling policy of the process. */
int
sched_getscheduler(pid_t pid)
{
    return this_process(pid) ? proc_policy : -1;
}

/* Sets the scheduling policy and the priority of the process. Gives the
   old policy. */
int
sched_setscheduler(pid_t pid, int policy, const struct sched_param *param)
{
    int old = proc_policy;
    if (!this_process(pid))
        return -1;
    if (!good_param(policy, param)) {
        errno = EINVAL;
        return -1;
    }
    proc_policy = policy;
    proc_param = *param;
    return old;
}

/* Gives the time slice of SCHED_RR: one tick of the BIOS clock (about
   55 ms), the time unit of the DOS timers. */
int
sched_rr_get_interval(pid_t pid, struct timespec *interval)
{
    if (!this_process(pid))
        return -1;
    interval->tv_sec = 0;
    interval->tv_nsec = 54925494L;
    return 0;
}
