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
 * The process kernel of 32-bit DOS: the calls of the process kernel of
 * clang-retro/dos-sdk (kernel/kernel.h there), inside the library.
 * kernel.c calls __msdos_k32_call, which kernel/kernel.c of dos-sdk does
 * for 16-bit DOS.
 *
 * All processes of a session run the same program at the same addresses,
 * in one DOS/32A instance. Each process has its own copy of these areas,
 * which a switch copies to the save area of the old process and back
 * from that of the new one (kswitch.S):
 *
 *   - the data, the BSS and the stack of the program,
 *   - the heap up to the break (sbrk.c),
 *   - the transfer buffer (int21.c),
 *   - the job file table of the PSP, which maps the handles to files.
 *
 * The save areas and the state of the kernel are in the top of the heap
 * block, which the kernel takes when the session starts. The timer (IRQ
 * 0) switches processes after KSLICE ticks, when it stopped the code of
 * the program on the stack of the program (kswitch.S).
 *
 * Pipes have two handles of the NUL device; the kernel serves their read,
 * write, close and force duplicate calls (k32_dos). A program that a
 * process starts (INT 21h 4B00h) runs in real mode, and no other process
 * runs until it ends.
 */

#include "../local-msdos.h"
#include <dpmi.h>
#include <signal.h>
#include <string.h>

/* The limits, as in the kernel of 16-bit DOS. */
#define KPROC_MAX  16
#define KPIPES     8
#define KPIPE_SIZE 4096
#define KSLICE     2
#define KSTACK     8192
/* The most handles that a save area keeps. */
#define KJFT_MAX 256
enum { PID_FIRST = 2, PID_LAST = 0x5f };

/* The errors of the kernel (kernel.h of dos-sdk). */
enum {
    KEBUSY = 1,
    KENOXMS,
    KENOMEM,
    KEAGAIN,
    KECHILD,
    KEINVAL,
    KESRCH,
    KEMFILE,
    KEINTR,
    KEPERM,
};
/* The DOS errors of a pipe call: no reader, and a signal came. */
#define KDOS_EPIPE 0x6d
#define KDOS_EINTR 0xf0

/* The states of a process. */
enum { K_FREE, K_RUN, K_READY, K_WAIT, K_ZOMBIE, K_BLOCK };

/* One process. kswitch.S uses esp and resume, which come first. */
struct k32_proc {
    uint32_t esp;    /* the stack of the process when it stopped */
    int      resume; /* the value that __msdos_kswap returns to it */
    uint8_t  state, waking, intr, exec;
    uint8_t  pipe, end; /* the pipe end that a K_BLOCK process waits for */
    uint16_t jft_n;     /* the handles in its saved job file table */
    int      pid, ppid, pgid, status, wait_pid;
    char    *save; /* its save area, and the size of that area */
    size_t   save_size;
};

/* One pipe. */
struct k32_pipe {
    uint8_t  used;
    uint8_t  sft[2];  /* the SFT entry of each end (0 read, 1 write) */
    uint8_t  open[2]; /* the end has handles */
    uint16_t head;    /* the first byte to read */
    uint16_t count;   /* the bytes in the buffer */
    uint8_t  buf[KPIPE_SIZE];
};

/* A block of the save memory: its size with this header, and whether it is
 * in use. */
struct k32_block {
    size_t size, used;
};

/* The state of the kernel. kswitch.S uses busy, slice and eip, which come
 * first. */
struct k32_state {
    volatile uint32_t busy;  /* the kernel runs: the timer does not switch */
    volatile int32_t  slice; /* the ticks that remain to the running process */
    uint32_t          eip;   /* where the timer stopped the process */
    struct k32_proc   procs[KPROC_MAX];
    struct k32_proc  *cur;
    int               next_pid;
    struct k32_pipe   pipes[KPIPES];
    char             *mem, *mem_end; /* the save memory */
    __dpmi_paddr      old08;
    uint32_t          stack[KSTACK / 4];
};

/* The state, and the top of the kernel stack (kswitch.S). These variables
 * have the same value in all processes. */
struct k32_state *__msdos_kstate;
uint32_t          __msdos_kstack_top;
#define K __msdos_kstate

/* kswitch.S */
int                           __msdos_kswap(uint32_t *save, struct k32_proc *next);
int                           __msdos_kfork(struct k32_proc *child);
void                          __msdos_ktimer(void);
extern __dpmi_paddr           __msdos_kold08;
extern unsigned short         __msdos_ktimer_ds;
/* crt0.S: the data of the program, up to the top of the stack. */
extern char                   __msdos_dpmi_data_first[];
extern char                  *__msdos_dpmi_stack_top;
/* sbrk.c, sigcore.c */
extern char                  *__msdos_brk, *__msdos_heap_base, *__msdos_heap_end;
extern volatile unsigned char __msdos_sig_async[_NSIG];
int                           __msdos_int21_pm(struct __msdos_regs *r);
/* Called by kswitch.S. */
struct k32_proc              *__msdos_kload(struct k32_proc *next, int save);
int                           __msdos_ksnapshot(struct k32_proc *child);
void                          __msdos_kpreempt(void);

/* ---- DOS calls of the kernel, which do not go through k32_dos ---- */

/* Calls DOS function AX with BX and CX. Returns AX, or -1 on an error. */
static int
dos(uint32_t ax, uint32_t bx, uint32_t cx, uint32_t dx)
{
    struct __msdos_regs r = { .ax = ax, .bx = bx, .cx = cx, .dx = dx };
    return __msdos_int21_pm(&r) ? -1 : (int)(r.ax & 0xffff);
}

/* Returns the job file table of the program, and its size in *N. */
static uint8_t *
jft(uint16_t *n)
{
    const uint8_t *psp = (const uint8_t *)((uintptr_t)__msdos_psp << 4);
    uint32_t       fp = *(const uint32_t *)(psp + 0x34);
    *n = *(const uint16_t *)(psp + 0x32);
    if (*n > KJFT_MAX)
        *n = KJFT_MAX;
    return (uint8_t *)(((fp >> 16) << 4) + (fp & 0xffff));
}

/* Takes one reference away from SFT entry SFT: puts it in a closed handle
 * and closes that handle. */
static void
sft_drop(uint8_t sft)
{
    uint16_t n;
    uint8_t *t = jft(&n);
    for (uint16_t h = 0; h < n; h++)
        if (t[h] == 0xff) {
            t[h] = sft;
            dos(0x3e00, h, 0, 0);
            t[h] = 0xff;
            return;
        }
}

/* ---- the save memory ---- */

/* Returns a block of N bytes of the save memory, or a null pointer. Joins
 * free blocks on the way. */
static void *
mem_alloc(size_t n)
{
    n = (n + sizeof(struct k32_block) + 15) & ~(size_t)15;
    for (char *p = K->mem; p < K->mem_end;) {
        struct k32_block *b = (struct k32_block *)p;
        if (!b->used) {
            /* Join the free blocks that follow. */
            struct k32_block *next;
            while (p + b->size < K->mem_end && !(next = (struct k32_block *)(p + b->size))->used)
                b->size += next->size;
            if (b->size >= n) {
                if (b->size - n >= 64) {
                    struct k32_block *rest = (struct k32_block *)(p + n);
                    rest->size = b->size - n;
                    rest->used = 0;
                    b->size = n;
                }
                b->used = 1;
                return b + 1;
            }
        }
        p += b->size;
    }
    return NULL;
}

/* Gives back a block of mem_alloc. */
static void
mem_free(void *p)
{
    if (p)
        ((struct k32_block *)p - 1)->used = 0;
}

/* ---- the memory of the processes ---- */

/* The sizes of the fixed areas of a save area: the data and the stack,
 * then the transfer buffer, then the job file table. The heap follows. */
static size_t
data_size(void)
{
    return (size_t)(__msdos_dpmi_stack_top - __msdos_dpmi_data_first);
}
#define TB_AT   (data_size())
#define JFT_AT  (TB_AT + __DPMI_TB_SIZE)
#define HEAP_AT (JFT_AT + KJFT_MAX)

/* Makes the save area of P large enough for the memory of the running
 * program. Returns 0 or KENOMEM. */
static int
save_room(struct k32_proc *p)
{
    size_t need = HEAP_AT + (size_t)(__msdos_brk - __msdos_heap_base);
    if (p->save && p->save_size >= need)
        return 0;
    /* Some room for the heap to grow, so that a switch seldom moves it. */
    need += 64 * 1024;
    char *s = mem_alloc(need);
    if (!s)
        return KENOMEM;
    mem_free(p->save);
    p->save = s;
    p->save_size = need;
    return 0;
}

/* Copies the memory of the running program to the save area of P, which
 * save_room made large enough. */
static void
save_to(struct k32_proc *p)
{
    uint16_t n;
    uint8_t *t = jft(&n);
    memcpy(p->save, __msdos_dpmi_data_first, data_size());
    memcpy(p->save + TB_AT, __dpmi_tb, __DPMI_TB_SIZE);
    memcpy(p->save + JFT_AT, t, n);
    p->jft_n = n;
    memcpy(p->save + HEAP_AT, __msdos_heap_base, (size_t)(__msdos_brk - __msdos_heap_base));
}

/* Copies the memory of P from its save area to the program. */
static void
load_from(const struct k32_proc *p)
{
    uint16_t n;
    uint8_t *t = jft(&n);
    memcpy(__msdos_dpmi_data_first, p->save, data_size());
    memcpy(__dpmi_tb, p->save + TB_AT, __DPMI_TB_SIZE);
    memcpy(t, p->save + JFT_AT, p->jft_n < n ? p->jft_n : n);
    /* The break of P is now in the data. */
    memcpy(__msdos_heap_base, p->save + HEAP_AT, (size_t)(__msdos_brk - __msdos_heap_base));
}

/* Returns the address in the save area of P of the variable at ADDR in
 * the data of the program. */
static char *
saved(const struct k32_proc *p, const volatile void *addr)
{
    return p->save + ((const char *)addr - __msdos_dpmi_data_first);
}

/* kswitch.S, on the kernel stack: saves the running process when SAVE is
 * set, then loads NEXT. Returns NEXT. */
struct k32_proc *
__msdos_kload(struct k32_proc *next, int save)
{
    if (save)
        save_to(K->cur);
    load_from(next);
    K->cur = next;
    next->state = K_RUN;
    K->slice = KSLICE;
    return next;
}

/* kswitch.S: copies the running program to the save area of CHILD.
 * Returns 1, or minus KENOMEM. */
int
__msdos_ksnapshot(struct k32_proc *child)
{
    if (save_room(child))
        return -KENOMEM;
    save_to(child);
    return 1;
}

/* ---- processes ---- */

/* Returns the process with process ID PID, or a null pointer. */
static struct k32_proc *
find(int pid)
{
    for (int i = 0; i < KPROC_MAX; i++)
        if (K->procs[i].state != K_FREE && K->procs[i].pid == pid)
            return &K->procs[i];
    return NULL;
}

/* Returns a process ID that no process of the session uses. */
static int
new_pid(void)
{
    for (;;) {
        int pid = K->next_pid;
        K->next_pid = pid >= PID_LAST ? PID_FIRST : pid + 1;
        if (!find(pid))
            return pid;
    }
}

static int pipe_ready(const struct k32_proc *p);

/* Returns the next process after the running one that can run, or a null
 * pointer. A process that waits for a pipe can run when the pipe is
 * ready. */
static struct k32_proc *
next_ready(void)
{
    int i = (int)(K->cur - K->procs);
    for (int k = 1; k < KPROC_MAX; k++) {
        struct k32_proc *p = &K->procs[(i + k) % KPROC_MAX];
        if (p->state == K_BLOCK && pipe_ready(p))
            p->state = K_READY;
        if (p->state == K_READY)
            return p;
    }
    return NULL;
}

/* Gives the processor to NEXT; the caller set the state of the running
 * process. Returns when the running process runs again: 0, or KENOMEM
 * when its memory cannot be saved (then nothing changed). */
static int
switch_to(struct k32_proc *next)
{
    if (save_room(K->cur))
        return KENOMEM;
    __msdos_kswap(&K->cur->esp, next);
    return 0;
}

/* Gives the processor to the next process that can run, if there is one.
 * The running process stays ready. */
static void
run_next(void)
{
    struct k32_proc *next = next_ready();
    K->slice = KSLICE;
    if (!next)
        return;
    K->cur->state = K_READY;
    if (switch_to(next))
        K->cur->state = K_RUN;
}

/* kswitch.S: the timer stopped the running process. */
void
__msdos_kpreempt(void)
{
    run_next();
    K->busy = 0;
}

/* Tells whether signal SIG does nothing by default. */
static int
quiet(int sig)
{
    return sig == SIGCHLD || sig == SIGURG || sig == SIGWINCH || sig == SIGCONT;
}

/* Takes away the references of process P, which does not run, to the
 * files of its saved job file table. */
static void
drop_files(const struct k32_proc *p)
{
    const uint8_t *t = (const uint8_t *)p->save + JFT_AT;
    for (uint16_t h = 0; p->save && h < p->jft_n; h++)
        if (t[h] != 0xff)
            sft_drop(t[h]);
}

static void pipe_collect(void);
static void ended(struct k32_proc *dead, int status);

/* Sends signal SIG to process P: sets it in the signal table of P, and
 * ends a wait of P. SIGKILL ends a child at once, and so does a signal
 * that is not quiet when P runs a program in its place. */
static void
deliver(struct k32_proc *p, int sig)
{
    int child = p != &K->procs[0] && p != K->cur;
    if (child && (sig == SIGKILL || (p->exec && !quiet(sig)))) {
        drop_files(p);
        ended(p, sig);
        return;
    }
    if (p == K->cur) {
        __msdos_sig_async[sig] = 1;
        __msdos_sig_check = 1;
    } else {
        *saved(p, &__msdos_sig_async[sig]) = 1;
        *saved(p, &__msdos_sig_check) = 1;
    }
    if (!quiet(sig) && (p->state == K_WAIT || p->state == K_BLOCK)) {
        p->intr = 1;
        p->state = K_READY;
    }
}

/* Records that process DEAD ended with wait status STATUS, after its
 * files are closed: frees its save area, gives its children to the first
 * process, wakes its parent and sends it SIGCHLD. */
static void
ended(struct k32_proc *dead, int status)
{
    mem_free(dead->save);
    dead->save = NULL;
    dead->save_size = 0;
    dead->jft_n = 0;
    dead->status = status;
    dead->state = K_ZOMBIE;
    for (int i = 0; i < KPROC_MAX; i++) {
        struct k32_proc *p = &K->procs[i];
        if (p->state == K_FREE || p->ppid != dead->pid)
            continue;
        if (p->state == K_ZOMBIE)
            p->state = K_FREE;
        else
            p->ppid = K->procs[0].pid;
    }
    struct k32_proc *parent = find(dead->ppid);
    if (parent) {
        if (parent->state == K_WAIT && (parent->wait_pid == -1 || parent->wait_pid == dead->pid)) {
            parent->state = K_READY;
            parent->waking = 1;
        }
        deliver(parent, SIGCHLD);
    }
    pipe_collect();
}

/* Gives back the hook of the timer and ends the session: the processes
 * that remain lose their files. */
static void
session_end(void)
{
    __dpmi_set_protected_mode_interrupt_vector(0x08, &K->old08);
    __msdos_k32_dos = NULL;
    __msdos_k32_exit = NULL;
    for (int i = 1; i < KPROC_MAX; i++) {
        struct k32_proc *p = &K->procs[i];
        if (p->state != K_FREE && p->state != K_ZOMBIE)
            drop_files(p);
    }
    __msdos_kstate = NULL;
    __msdos_ksession = 0;
}

/* Ends the running process with wait status STATUS. A child closes its
 * handles and the next process runs; the first process ends the session
 * and returns. */
static void
k_exit(int status)
{
    if (K->cur == &K->procs[0]) {
        session_end();
        return;
    }
    uint16_t n;
    uint8_t *t = jft(&n);
    for (uint16_t h = 0; h < n; h++)
        if (t[h] != 0xff)
            dos(0x3e00, h, 0, 0);
    ended(K->cur, status);
    struct k32_proc *next = next_ready();
    if (!next) {
        /* All the others wait: the first process runs, and its wait or
         * read fails with EINTR. */
        next = &K->procs[0];
        next->intr = 1;
    }
    __msdos_kswap(NULL, next);
}

/* _exit.c, in a session: KERNEL_EXIT. */
static void
k32_exit(int status)
{
    K->busy = 1;
    k_exit(status);
}

/* Gives the child of a fork its own reference to each open file: a
 * duplicate adds a reference, and the kernel clears the new handle.
 * Returns 0, or KEAGAIN when DOS has no handle. */
static int
jft_share(void)
{
    uint16_t n;
    uint8_t *t = jft(&n);
    for (uint16_t h = 0; h < n; h++) {
        if (t[h] == 0xff)
            continue;
        int d = dos(0x4500, h, 0, 0);
        if (d < 0) {
            while (h-- > 0)
                if (t[h] != 0xff)
                    sft_drop(t[h]);
            return KEAGAIN;
        }
        t[d] = 0xff;
    }
    return 0;
}

/* KERNEL_FORK. Returns the child's process ID in the parent, and 0 with
 * *BX its own process ID in the child; or minus an error. */
static int
k_fork(uint16_t *bx)
{
    struct k32_proc *child = NULL;
    for (int i = 1; i < KPROC_MAX && !child; i++)
        if (K->procs[i].state == K_FREE)
            child = &K->procs[i];
    if (!child)
        return -KEAGAIN;
    int err = jft_share();
    if (err)
        return -err;
    struct k32_proc *self = K->cur;
    int              pid = new_pid();
    *child
        = (struct k32_proc) { .state = K_READY, .pid = pid, .ppid = self->pid, .pgid = self->pgid };
    int r = __msdos_kfork(child);
    if (r == 0) {
        /* The child, which runs the first time. */
        *bx = (uint16_t)K->cur->pid;
        return 0;
    }
    if (r < 0) {
        uint16_t n;
        uint8_t *t = jft(&n);
        for (uint16_t h = 0; h < n; h++)
            if (t[h] != 0xff)
                sft_drop(t[h]);
        child->state = K_FREE;
        return r;
    }
    return pid;
}

/* Frees one ended child that PID selects (-1 for any child) and sets its
 * ID and status in *BX and *DX. Returns 1 when one was freed, 0 when a
 * matching child still runs, and -1 when no child matches. */
static int
reap(int pid, uint16_t *bx, uint16_t *dx)
{
    int match = 0;
    for (int i = 0; i < KPROC_MAX; i++) {
        struct k32_proc *p = &K->procs[i];
        if (p->state == K_FREE || p->ppid != K->cur->pid || (pid != -1 && p->pid != pid))
            continue;
        match = 1;
        if (p->state == K_ZOMBIE) {
            *bx = (uint16_t)p->pid;
            *dx = (uint16_t)p->status;
            p->state = K_FREE;
            return 1;
        }
    }
    return match ? 0 : -1;
}

/* KERNEL_WAIT. Returns the process ID, 0 with KERNEL_WNOHANG, or minus an
 * error. */
static int
k_wait(uint16_t *bx, uint16_t *cx, uint16_t *dx)
{
    int pid = (int16_t)*bx;
    for (;;) {
        int r = reap(pid, bx, dx);
        if (r > 0)
            return *bx;
        if (r < 0)
            return -KECHILD;
        if (*cx & 1)
            return 0;
        struct k32_proc *next = next_ready();
        if (!next)
            return -KECHILD;
        K->cur->state = K_WAIT;
        K->cur->wait_pid = pid;
        int err = switch_to(next);
        if (err) {
            K->cur->state = K_RUN;
            return -err;
        }
        K->cur->waking = 0;
        if (K->cur->intr) {
            K->cur->intr = 0;
            if (reap(pid, bx, dx) > 0)
                return *bx;
            return -KEINTR;
        }
    }
}

/* KERNEL_KILL. Returns 0, or minus an error; *DX tells whether the caller
 * is one of the targets. */
static int
k_kill(int pid, int sig, uint16_t *dx)
{
    if (sig < 0 || sig >= _NSIG)
        return -KEINVAL;
    int found = 0, self = 0;
    for (int i = 0; i < KPROC_MAX; i++) {
        struct k32_proc *p = &K->procs[i];
        if (p->state == K_FREE)
            continue;
        int match = pid > 0 ? p->pid == pid
            : pid == 0      ? p->pgid == K->cur->pgid
            : pid == -1     ? p != K->cur
                            : p->pgid == -pid;
        if (!match)
            continue;
        found = 1;
        if (p == K->cur)
            self = 1;
        else if (sig && p->state != K_ZOMBIE)
            deliver(p, sig);
    }
    if (!found)
        return -KESRCH;
    *dx = (uint16_t)self;
    return 0;
}

/* Returns the process that a process group call names: the caller for
 * PID 0. */
static struct k32_proc *
group_target(int pid)
{
    struct k32_proc *p = pid == 0 ? K->cur : find(pid);
    return p && p->state != K_ZOMBIE ? p : NULL;
}

/* KERNEL_SETPGID. Returns 0 or minus an error. */
static int
k_setpgid(int pid, int pgid)
{
    struct k32_proc *p = group_target(pid);
    if (!p || (p != K->cur && p->ppid != K->cur->pid))
        return -KESRCH;
    if (!pgid)
        pgid = p->pid;
    int known = pgid == p->pid;
    for (int i = 0; i < KPROC_MAX && !known; i++)
        known = K->procs[i].state != K_FREE && K->procs[i].pgid == pgid;
    if (!known)
        return -KEPERM;
    p->pgid = pgid;
    return 0;
}

/* ---- pipes ---- */

/* Finds the open pipe end of handle H of the running process. Returns
 * the pipe number times 2 plus the end, or -1. */
static int
handle_end(uint32_t h)
{
    uint16_t n;
    uint8_t *t = jft(&n);
    if (h >= n || t[h] == 0xff)
        return -1;
    for (int i = 0; i < KPIPES; i++)
        for (int e = 0; e < 2; e++)
            if (K->pipes[i].used && K->pipes[i].open[e] && K->pipes[i].sft[e] == t[h])
                return i * 2 + e;
    return -1;
}

/* Tells which pipe end handle FD is: see local-msdos.h. */
int
__msdos_k32_pipe_end(int fd)
{
    if (!K)
        return -1;
    int pe = handle_end((uint32_t)fd);
    return pe < 0 ? -1 : pe & 1;
}

/* Counts the handles to end E of pipe I: those of the running process,
 * and those in the saved tables of the other processes. */
static unsigned
handles(int i, int e)
{
    uint8_t  sft = K->pipes[i].sft[e];
    uint16_t n;
    uint8_t *t = jft(&n);
    unsigned c = 0;
    for (uint16_t h = 0; h < n; h++)
        c += t[h] == sft;
    for (int k = 0; k < KPROC_MAX; k++) {
        const struct k32_proc *p = &K->procs[k];
        if (p == K->cur || p->state == K_FREE || p->state == K_ZOMBIE || !p->save)
            continue;
        const uint8_t *s = (const uint8_t *)p->save + JFT_AT;
        for (uint16_t h = 0; h < p->jft_n; h++)
            c += s[h] == sft;
    }
    return c;
}

/* Closes the pipe ends that no process has a handle to, and frees the
 * pipes with two closed ends. */
static void
pipe_collect(void)
{
    for (int i = 0; i < KPIPES; i++) {
        struct k32_pipe *q = &K->pipes[i];
        if (!q->used)
            continue;
        for (int e = 0; e < 2; e++)
            if (q->open[e] && handles(i, e) == 0)
                q->open[e] = 0;
        if (!q->open[0] && !q->open[1])
            q->used = 0;
    }
}

/* Tells whether process P, which waits for a pipe, can continue. */
static int
pipe_ready(const struct k32_proc *p)
{
    const struct k32_pipe *q = &K->pipes[p->pipe];
    if (p->end == 0)
        return q->count || !q->open[1];
    return q->count < KPIPE_SIZE || !q->open[0];
}

/* KERNEL_PIPE. Returns the read handle with the write handle in *DX, or
 * minus an error. */
static int
k_pipe(uint16_t *dx)
{
    struct k32_pipe *q = NULL;
    for (int i = 0; i < KPIPES && !q; i++)
        if (!K->pipes[i].used)
            q = &K->pipes[i];
    if (!q)
        return -KEAGAIN;
    static const char nul[] = "NUL";
    int               r = dos(0x3d02, 0, 0, (uint32_t)(uintptr_t)nul);
    if (r < 0)
        return -KEMFILE;
    int w = dos(0x3d02, 0, 0, (uint32_t)(uintptr_t)nul);
    if (w < 0) {
        dos(0x3e00, (uint32_t)r, 0, 0);
        return -KEMFILE;
    }
    uint16_t n;
    uint8_t *t = jft(&n);
    *q = (struct k32_pipe) {
        .used = 1, .sft = { t[r], t[w] },
             .open = { 1,    1    }
    };
    *dx = (uint16_t)w;
    return r;
}

/* Makes the running process wait for end E of pipe I. Returns 1 when a
 * signal came or no other process can run, else 0: the caller then tries
 * again. */
static int
block(int i, int e)
{
    struct k32_proc *next = next_ready();
    if (next) {
        K->cur->state = K_BLOCK;
        K->cur->pipe = (uint8_t)i;
        K->cur->end = (uint8_t)e;
        if (switch_to(next))
            K->cur->state = K_RUN;
    } else {
        /* No other process can run, so none can make the pipe ready:
         * the call fails as if a signal came. */
        return 1;
    }
    if (K->cur->intr) {
        K->cur->intr = 0;
        return 1;
    }
    return 0;
}

/* Reads a pipe for INT 21h 3Fh: CX bytes to DS:EDX. */
static int
pipe_read(int i, struct __msdos_regs *r)
{
    struct k32_pipe *q = &K->pipes[i];
    while (!q->count && q->open[1])
        if (block(i, 0)) {
            r->ax = KDOS_EINTR;
            return 1;
        }
    uint32_t n = r->cx < q->count ? r->cx : q->count;
    uint8_t *d = (uint8_t *)(uintptr_t)r->dx;
    for (uint32_t k = 0; k < n; k++) {
        d[k] = q->buf[q->head];
        q->head = (q->head + 1) % KPIPE_SIZE;
    }
    q->count -= (uint16_t)n;
    r->ax = n;
    return 0;
}

/* Writes a pipe for INT 21h 40h: CX bytes from DS:EDX. */
static int
pipe_write(int i, struct __msdos_regs *r)
{
    struct k32_pipe *q = &K->pipes[i];
    const uint8_t   *s = (const uint8_t *)(uintptr_t)r->dx;
    uint32_t         done = 0;
    while (done < r->cx) {
        if (!q->open[0]) {
            /* No process can read: SIGPIPE, and the error EPIPE. */
            deliver(K->cur, SIGPIPE);
            if (done)
                break;
            r->ax = KDOS_EPIPE;
            return 1;
        }
        if (q->count == KPIPE_SIZE) {
            if (block(i, 1)) {
                if (done)
                    break;
                r->ax = KDOS_EINTR;
                return 1;
            }
            continue;
        }
        uint16_t tail = (q->head + q->count) % KPIPE_SIZE;
        q->buf[tail] = s[done++];
        q->count++;
    }
    r->ax = done;
    return 0;
}

/* Serves an INT 21h call of the program (dpmi/int21.c): the pipe calls,
 * and the end of a child (4Ch). Returns the carry flag, or -1 when the
 * call goes to DOS. */
static int
k32_dos(struct __msdos_regs *r)
{
    if (!K || K->busy)
        return -1;
    uint8_t ah = (uint8_t)(r->ax >> 8);
    if (ah == 0x4c) {
        if (K->cur != &K->procs[0]) {
            K->busy = 1;
            k_exit((int)(r->ax & 0xff) << 8);
        }
        return -1;
    }
    if (ah != 0x3e && ah != 0x3f && ah != 0x40 && ah != 0x46)
        return -1;
    int pe = handle_end(r->bx);
    if (pe < 0 && (ah != 0x46 || handle_end(r->cx) < 0))
        return -1;
    K->busy = 1;
    int c;
    if (ah == 0x3e || ah == 0x46) {
        c = __msdos_int21_pm(r);
        pipe_collect();
    } else if ((pe & 1) != (ah == 0x40)) {
        r->ax = 0x05; /* access denied: the wrong end */
        c = 1;
    } else {
        c = ah == 0x3f ? pipe_read(pe >> 1, r) : pipe_write(pe >> 1, r);
    }
    K->busy = 0;
    return c;
}

/* ---- the session ---- */

/* Starts a session: takes the top of the heap block for the kernel and
 * the save areas, and hooks the timer. See local-msdos.h. */
int
__msdos_k32_start(void)
{
    if (K)
        return 0;
    if (__dpmi_tb_alloc() < 0)
        return KENOMEM;
    /* A quarter of the free heap stays for the heaps of the processes. */
    size_t free = (size_t)(__msdos_heap_end - __msdos_brk);
    size_t take = (free - free / 4) & ~(size_t)0xfff;
    if (take < sizeof(struct k32_state) + 256 * 1024)
        return KENOMEM;
    char             *base = __msdos_heap_end - take;
    struct k32_state *k = (struct k32_state *)base;
    memset(k, 0, sizeof(*k));
    k->mem = base + ((sizeof(*k) + 15) & ~(size_t)15);
    k->mem_end = __msdos_heap_end;
    struct k32_block *b = (struct k32_block *)k->mem;
    b->size = (size_t)(k->mem_end - k->mem);
    b->used = 0;
    int pid = __msdos_psp;
    k->procs[0] = (struct k32_proc) { .state = K_RUN, .pid = pid, .pgid = pid };
    k->cur = &k->procs[0];
    k->next_pid = PID_FIRST;
    k->slice = KSLICE;
    __msdos_heap_end = base;
    __msdos_kstack_top = (uint32_t)(uintptr_t)(k->stack + KSTACK / 4);

    /* The timer: the previous handler stays the next one. */
    unsigned short cs, ds;
    __asm__("movw %%cs, %0" : "=r"(cs));
    __asm__("movw %%ds, %0" : "=r"(ds));
    __dpmi_get_protected_mode_interrupt_vector(0x08, &k->old08);
    __msdos_kold08 = k->old08;
    __msdos_ktimer_ds = ds;
    __msdos_k32_dos = k32_dos;
    __msdos_k32_exit = k32_exit;
    K = k;
    __dpmi_paddr a = { .offset32 = (unsigned long)(uintptr_t)__msdos_ktimer, .selector = cs };
    __dpmi_set_protected_mode_interrupt_vector(0x08, &a);
    return 0;
}

/* A kernel call: see local-msdos.h. */
int
__msdos_k32_call(unsigned fn, uint16_t *bx, uint16_t *cx, uint16_t *dx)
{
    if (fn == __MSDOS_KEXIT && !K)
        return 0;
    if (!K && fn != __MSDOS_KFORK && fn != __MSDOS_KPIPE && fn != __MSDOS_KSIGINIT
        && fn != __MSDOS_KSETPGID) {
        if (fn == __MSDOS_KWAIT)
            return -KECHILD;
        if (fn == __MSDOS_KKILL || fn == __MSDOS_KGETPGID)
            return -KESRCH;
        return 0;
    }
    int err = __msdos_k32_start();
    if (err)
        return -err;
    K->busy = 1;
    int r = 0;
    switch (fn) {
    case __MSDOS_KFORK:
        r = k_fork(bx);
        break;
    case __MSDOS_KEXIT:
        k_exit((int16_t)*bx);
        return 0;
    case __MSDOS_KWAIT:
        r = k_wait(bx, cx, dx);
        break;
    case __MSDOS_KYIELD:
        run_next();
        break;
    case __MSDOS_KPIPE:
        r = k_pipe(dx);
        break;
    case __MSDOS_KSIGINIT:
        break;
    case __MSDOS_KKILL:
        r = k_kill((int16_t)*bx, (int16_t)*cx, dx);
        break;
    case __MSDOS_KSETPGID:
        r = k_setpgid((int16_t)*bx, (int16_t)*cx);
        break;
    case __MSDOS_KGETPGID: {
        struct k32_proc *p = group_target((int16_t)*bx);
        r = p ? p->pgid : -KESRCH;
        break;
    }
    case __MSDOS_KEXEC:
        K->cur->exec = *bx != 0;
        break;
    default:
        r = -KEINVAL;
        break;
    }
    /* A session that ended has no state. */
    if (K)
        K->busy = 0;
    return r;
}
