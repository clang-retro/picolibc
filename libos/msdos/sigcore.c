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
 * The POSIX signals of DOS. DOS has one process, so all signals come from
 * the program itself (kill, raise, sigqueue, abort), from a timer
 * (setitimer and alarm, itimer.c), or from Ctrl-C (INT 23h).
 *
 * A signal from the program is delivered at once, if it is not blocked.
 * A signal from a timer or from Ctrl-C is delivered at the next safe
 * point: after the next DOS call of the program (__msdos_int21), or in
 * sigsuspend, pause and the sleep calls. A program that runs in a loop
 * with no DOS call does not get these signals until the loop ends.
 */

#include "local-msdos.h"
#include <dos.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#ifdef __DPMI__
#include <dpmi.h>
#endif

#define SIG_BIT(s) ((sigset_t)1 << (s))

/* SIGKILL and SIGSTOP cannot be caught, ignored or blocked. */
#define SIG_FIXED (SIG_BIT(SIGKILL) | SIG_BIT(SIGSTOP))

/* The signals that an interrupt handler or the timer marks. Each is one
 * byte, so an interrupt can set it while the program reads the others. */
volatile unsigned char  __msdos_sig_async[_NSIG];

/* The timer check of itimer.c, when a timer runs. */
void                    (*__msdos_sig_timer)(void);

static struct sigaction sig_act[_NSIG];
static siginfo_t        sig_info[_NSIG];
static sigset_t         sig_blocked;
static sigset_t         sig_pending;
static stack_t          sig_stack = { NULL, SS_DISABLE, 0 };
static int              sig_busy;

/* The default action of sig: ignore, or end the program with the exit
 * code 128 + sig, as a shell reports a signal. */
static void
sig_default(int sig)
{
    switch (sig) {
    case SIGCHLD:
    case SIGURG:
    case SIGWINCH:
    case SIGCONT:
    case SIGSTOP:
    case SIGTSTP:
    case SIGTTIN:
    case SIGTTOU:
        return;
    default:
#ifdef __MSDOS_KERNEL
        __msdos_kernel_die(sig);
#else
        _exit(128 + sig);
#endif
    }
}

/* Run the action of sig. The handler runs with sa_mask and sig blocked. */
static void
sig_run(int sig)
{
    struct sigaction *a = &sig_act[sig];
    _sig_func_ptr     h = a->sa_handler;
    sigset_t          old = sig_blocked;
    siginfo_t         info;

    if (h == SIG_IGN)
        return;
    if (h == SIG_DFL) {
        sig_default(sig);
        return;
    }
    __msdos_sig_count++;
    sig_blocked |= a->sa_mask & ~SIG_FIXED;
    if (!(a->sa_flags & SA_NODEFER))
        sig_blocked |= SIG_BIT(sig);
    info = sig_info[sig];
    if (a->sa_flags & SA_SIGINFO) {
        void (*f)(int, siginfo_t *, void *) = a->sa_sigaction;
        if (a->sa_flags & SA_RESETHAND) {
            a->sa_handler = SIG_DFL;
            a->sa_flags &= ~SA_SIGINFO;
        }
        f(sig, &info, NULL);
    } else {
        if (a->sa_flags & SA_RESETHAND)
            a->sa_handler = SIG_DFL;
        h(sig);
    }
    sig_blocked = old;
}

/* Move the signals that interrupts and timers marked into the pending
 * set. */
static void
sig_collect(void)
{
    int s;
    __msdos_sig_check = 0;
    if (__msdos_sig_timer) {
        __msdos_sig_check = 1;
        __msdos_sig_timer();
    }
    for (s = 1; s < _NSIG; s++) {
        if (__msdos_sig_async[s]) {
            __msdos_sig_async[s] = 0;
            if (!(sig_pending & SIG_BIT(s))) {
                memset(&sig_info[s], 0, sizeof(sig_info[s]));
                sig_info[s].si_signo = s;
                sig_info[s].si_code
                    = s == SIGALRM || s == SIGVTALRM || s == SIGPROF ? SI_TIMER : SI_USER;
            }
            sig_pending |= SIG_BIT(s);
        }
    }
}

/* Deliver the pending signals that are not blocked, lowest number first.
 * Returns the number of signals delivered. errno is kept. */
static int
sig_deliver(void)
{
    int n = 0, s, saved = errno;
    for (;;) {
        sigset_t ready = sig_pending & ~sig_blocked;
        if (!ready)
            break;
        for (s = 1; !(ready & SIG_BIT(s)); s++)
            ;
        sig_pending &= ~SIG_BIT(s);
        sig_run(s);
        n++;
    }
    errno = saved;
    return n;
}

/* The poller of __msdos_int21: collect and deliver the signals. A signal
 * handler that makes a DOS call does not start a second delivery. */
static void
sig_poll(void)
{
    if (sig_busy)
        return;
    sig_busy = 1;
    sig_collect();
    sig_deliver();
    sig_busy = 0;
}

/* Make sure that __msdos_int21 delivers the signals. */
void
__msdos_sig_init(void)
{
    __msdos_sig_poller = sig_poll;
}

#ifdef __DPMI__
extern unsigned short __msdos_sigint_ds;
void                  __msdos_sigint_pm(void);

/* Catch Ctrl-C: the DPMI host gives INT 23h to __msdos_sigint_pm. */
static void
hook_ctrl_c(void)
{
    static int     done;
    __dpmi_paddr   a;
    unsigned short cs, ds;
    if (done)
        return;
    done = 1;
    __asm__("movw %%cs, %0" : "=r"(cs));
    __asm__("movw %%ds, %0" : "=r"(ds));
    __msdos_sigint_ds = ds;
    a.selector = cs;
    a.offset32 = (unsigned long)(uintptr_t)__msdos_sigint_pm;
    __dpmi_set_protected_mode_interrupt_vector(0x23, &a);
}
#elif !defined(__WINDOWS__)
/* INT 23h: mark SIGINT, and return to DOS, which continues the call. */
static void __interrupt __far
on_ctrl_c(void)
{
    __msdos_sig_async[SIGINT] = 1;
    __msdos_sig_check = 1;
}

/* Catch Ctrl-C with on_ctrl_c. DOS sets the old handler again when the
 * program ends. */
static void
hook_ctrl_c(void)
{
    static int done;
    if (done)
        return;
    done = 1;
    _dos_setvect(0x23, on_ctrl_c);
}
#else
/* Windows has no INT 23h for the program. */
static void
hook_ctrl_c(void)
{
}
#endif

/* Examine and change the action of sig. */
int
sigaction(int sig, const struct sigaction * restrict act, struct sigaction * restrict old)
{
    if (sig <= 0 || sig >= _NSIG || (act && (SIG_BIT(sig) & SIG_FIXED))) {
        errno = EINVAL;
        return -1;
    }
    __msdos_sig_init();
    if (old)
        *old = sig_act[sig];
    if (act) {
        sig_act[sig] = *act;
        sig_act[sig].sa_mask &= ~SIG_FIXED;
        /* Ctrl-C ends the program unless SIGINT has a handler or is
         * ignored: DOS does that with no hook. */
        if (sig == SIGINT && act->sa_handler != SIG_DFL)
            hook_ctrl_c();
        /* A pending signal that is now ignored is discarded. */
        if (act->sa_handler == SIG_IGN)
            sig_pending &= ~SIG_BIT(sig);
    }
    return 0;
}

/* Examine and change the blocked signals. Signals that become unblocked
 * and are pending are delivered before the call returns. */
int
sigprocmask(int how, const sigset_t * restrict set, sigset_t * restrict old)
{
    __msdos_sig_init();
    if (old)
        *old = sig_blocked;
    if (set) {
        switch (how) {
        case SIG_BLOCK:
            sig_blocked |= *set;
            break;
        case SIG_UNBLOCK:
            sig_blocked &= ~*set;
            break;
        case SIG_SETMASK:
            sig_blocked = *set;
            break;
        default:
            errno = EINVAL;
            return -1;
        }
        sig_blocked &= ~(SIG_FIXED | 1);
    }
    sig_collect();
    sig_deliver();
    return 0;
}

/* The signal mask is the same for all threads. */
int
pthread_sigmask(int how, const sigset_t * restrict set, sigset_t * restrict old)
{
    return sigprocmask(how, set, old) < 0 ? errno : 0;
}

/* The signals that are blocked and pending. */
int
sigpending(sigset_t *set)
{
    __msdos_sig_init();
    sig_collect();
    *set = sig_pending & sig_blocked;
    return 0;
}

/* Give the processor to the other threads while a call waits. With no
 * other thread, sched_yield gives the time slice to the host. */
static void
sig_idle(void)
{
    sched_yield();
}

/* Wait for a signal with the mask set to *mask. Returns -1 with EINTR
 * after a handler ran. */
int
sigsuspend(const sigset_t *mask)
{
    sigset_t old = sig_blocked;
    int      done = 0;

    __msdos_sig_init();
    sig_busy = 1;
    sig_blocked = *mask & ~(SIG_FIXED | 1);
    while (!done) {
        /* Function 0Bh lets DOS see a Ctrl-C from the keyboard. */
        struct __msdos_regs r = { .ax = 0x0b00 };
        __msdos_int21(&r);
        sig_collect();
        done = sig_deliver();
        if (!done)
            sig_idle();
    }
    sig_blocked = old;
    sig_busy = 0;
    sig_deliver();
    errno = EINTR;
    return -1;
}

/* Send sig to process pid, with the information info. In a session of
 * the process kernel of dos-sdk (kernel.c), the kernel sends it to the
 * other processes, and tells when this process is one of them. Else only
 * this process exists: pid 0 and -1 (all), the process ID and minus the
 * process ID (the process group) name it. */
static int
sig_send(pid_t pid, int sig, int code, union sigval value)
{
    pid_t self = getpid();
    if (sig < 0 || sig >= _NSIG) {
        errno = EINVAL;
        return -1;
    }
#ifdef __MSDOS_KERNEL
    if (__msdos_ksession && pid != self) {
        uint16_t bx = (uint16_t)pid, cx = (uint16_t)sig, dx = 0;
        if (__msdos_kernel_call(__MSDOS_KKILL, &bx, &cx, &dx) < 0)
            return -1;
        if (!dx)
            return 0;
        /* This process is one of them too. */
        pid = self;
    }
#endif
    if (pid != 0 && pid != -1 && pid != self && pid != -self) {
        errno = ESRCH;
        return -1;
    }
    if (sig == 0)
        return 0;
    if (sig == SIGKILL)
#ifdef __MSDOS_KERNEL
        __msdos_kernel_die(SIGKILL);
#else
        _exit(128 + SIGKILL);
#endif
    __msdos_sig_init();
    sig_collect();
    if (sig_act[sig].sa_handler == SIG_IGN)
        return 0;
    memset(&sig_info[sig], 0, sizeof(sig_info[sig]));
    sig_info[sig].si_signo = sig;
    sig_info[sig].si_code = code;
    sig_info[sig].si_pid = self;
    sig_info[sig].si_value = value;
    sig_pending |= SIG_BIT(sig);
    sig_deliver();
    return 0;
}

/* Send sig to a process. */
int
kill(pid_t pid, int sig)
{
    union sigval v;
    v.sival_int = 0;
    return sig_send(pid, sig, SI_USER, v);
}

/* Send sig with a value to a process. */
int
sigqueue(pid_t pid, int sig, const union sigval value)
{
    return sig_send(pid, sig, SI_QUEUE, value);
}

/* Send sig to a thread. All threads share one signal state, so this is
 * the same as raise. */
int
pthread_kill(pthread_t thread, int sig)
{
    (void)thread;
    return kill(getpid(), sig) < 0 ? errno : 0;
}

/* Set and get the alternate signal stack. The handlers run on the stack
 * of the program, so the stack is kept but not used. */
int
sigaltstack(const stack_t * restrict ss, stack_t * restrict old)
{
    if (old)
        *old = sig_stack;
    if (ss) {
        if (!(ss->ss_flags & SS_DISABLE) && ss->ss_size < MINSIGSTKSZ) {
            errno = ENOMEM;
            return -1;
        }
        sig_stack = *ss;
        sig_stack.ss_flags &= SS_DISABLE;
    }
    return 0;
}
