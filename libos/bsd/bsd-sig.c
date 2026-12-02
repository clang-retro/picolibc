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
 * Signals on FreeBSD, NetBSD and OpenBSD. The signal numbers of picolibc
 * are the 4.4BSD numbers. The library catches each signal with its own
 * handler (bsd_handler), which calls the handler of the program with
 * picolibc's siginfo_t.
 *
 * FreeBSD and OpenBSD put a trampoline on the stack that calls sigreturn
 * when bsd_handler returns. NetBSD 2.0 and later use the trampoline that
 * the C library gives: bsd_handler goes back to the interrupted code with
 * setcontext and does not return. NetBSD 1.x uses the trampoline of the
 * kernel.
 */

#include "bsd-unix.h"
#include <unistd.h>

/* The kernel sigaction flags, the same on the three BSDs. */
#define K_SA_ONSTACK   0x0001
#define K_SA_RESTART   0x0002
#define K_SA_RESETHAND 0x0004
#define K_SA_NOCLDSTOP 0x0008
#define K_SA_NODEFER   0x0010
#define K_SA_NOCLDWAIT 0x0020
#define K_SA_SIGINFO   0x0040

/* The kernel stack_t flags. */
#define K_SS_ONSTACK 0x0001
#define K_SS_DISABLE 0x0004

/* The kernel struct sigaction. */
#if defined(__FreeBSD__)
struct bsd_sigaction {
    void         (*handler)(int, void *, void *);
    int          flags;
    bsd_sigset_t mask;
};
#define SYS_sigaction   (FB(500000) ? 416 : 342)
#define SYS_sigprocmask 340
#define SYS_sigsuspend  341
#define SYS_sigpending  343
#define SYS_sigaltstack 53
#elif defined(__NetBSD__)
struct bsd_sigaction {
    void         (*handler)(int, void *, void *);
    bsd_sigset_t mask;
    int          flags;
};
#define SYS_sigaction14        291
#define SYS_sigaction_sigtramp 340
#define SYS_sigpending         292
#define SYS_sigprocmask        293
#define SYS_sigsuspend         294
#define SYS_sigaltstack        281
#define SYS_setcontext         308
#elif defined(__OpenBSD__)
struct bsd_sigaction {
    void     (*handler)(int, void *, void *);
    uint32_t mask;
    int      flags;
};
#define SYS_sigaction   46
#define SYS_sigprocmask 48
#define SYS_sigpending  52
#define SYS_sigsuspend  111
#define SYS_sigaltstack (OB(200405) ? 288 : 53)
#endif

/* The si_code values of a signal from kill and from sigqueue. */
#if defined(__FreeBSD__)
#define K_SI_USER  0x10001
#define K_SI_QUEUE 0x10002
#elif defined(__NetBSD__)
#define K_SI_USER  0
#define K_SI_QUEUE (-1)
#else
#define K_SI_USER  0
#define K_SI_QUEUE (-2)
#endif

/* The start of the kernel siginfo_t. */
#if defined(__FreeBSD__)
struct bsd_siginfo {
    int          si_signo;
    int          si_errno;
    int          si_code;
    int          si_pid;
    int          si_uid;
    int          si_status;
    void        *si_addr;
    union sigval si_value;
};
#elif defined(__NetBSD__)
struct bsd_siginfo {
    int si_signo;
    int si_code;
    int si_errno;
    union {
        struct {
            int          pid;
            int          uid;
            union sigval value;
        } rt;
        struct {
            int pid;
            int uid;
            int status;
        } child;
        void *addr;
    } u;
};
#else
struct bsd_siginfo {
    int si_signo;
    int si_code;
    int si_errno;
    union {
        struct {
            int pid;
            union {
                struct {
                    int          uid;
                    union sigval value;
                } kill;
                struct {
                    long utime, stime; /* clock_t */
                    int  status;
                } cld;
            } d;
        } proc;
        void *addr;
    } u;
};
#endif

/* Fill a picolibc siginfo_t from the kernel siginfo_t. */
static void
siginfo_from_kernel(siginfo_t *si, int sig, const struct bsd_siginfo *k)
{
    memset(si, 0, sizeof(*si));
    si->si_signo = sig;
    if (!k)
        return;
    si->si_errno = k->si_errno;
    if (k->si_code == K_SI_USER || k->si_code == K_SI_QUEUE) {
        si->si_code = k->si_code == K_SI_USER ? SI_USER : SI_QUEUE;
#if defined(__FreeBSD__)
        si->si_pid = k->si_pid;
        si->si_uid = (uid_t)k->si_uid;
        si->si_value = k->si_value;
#elif defined(__NetBSD__)
        si->si_pid = k->u.rt.pid;
        si->si_uid = (uid_t)k->u.rt.uid;
        si->si_value = k->u.rt.value;
#else
        si->si_pid = k->u.proc.pid;
        si->si_uid = (uid_t)k->u.proc.d.kill.uid;
        si->si_value = k->u.proc.d.kill.value;
#endif
        return;
    }
    si->si_code = k->si_code;
    switch (sig) {
    case SIGCHLD:
#if defined(__FreeBSD__)
        si->si_pid = k->si_pid;
        si->si_uid = (uid_t)k->si_uid;
        si->si_status = k->si_status;
#elif defined(__NetBSD__)
        si->si_pid = k->u.child.pid;
        si->si_uid = (uid_t)k->u.child.uid;
        si->si_status = k->u.child.status;
#else
        si->si_pid = k->u.proc.pid;
        si->si_status = k->u.proc.d.cld.status;
#endif
        break;
    case SIGILL:
    case SIGFPE:
    case SIGBUS:
    case SIGSEGV:
#if defined(__FreeBSD__)
        si->si_addr = k->si_addr;
#else
        si->si_addr = k->u.addr;
#endif
        break;
    }
}

/* The action that the program set for each signal. */
static struct sigaction actions[_NSIG];

#ifdef __NetBSD__
/* Nonzero when the kernel uses its own trampoline (NetBSD 1.x). Then the
 * second argument of the handler is a code, not a siginfo_t. */
static int nb_old;

/* The trampoline that the program gives the kernel. bsd_handler does not
 * return to it, so it only stops the program. */
static void
nb_tramp(void)
{
    _exit(127);
}
#endif

/* The handler of the kernel for every caught signal. Call the handler
 * that the program set. */
static void
bsd_handler(int sig, void *kinfo, void *kuc)
{
    struct sigaction act;

    if (sig <= 0 || sig >= _NSIG)
        goto out;
    act = actions[sig];
    if (act.sa_flags & SA_RESETHAND) {
        actions[sig].sa_handler = SIG_DFL;
        actions[sig].sa_flags &= ~SA_SIGINFO;
    }
    if (act.sa_handler != SIG_DFL && act.sa_handler != SIG_IGN) {
        if (act.sa_flags & SA_SIGINFO) {
            siginfo_t si;
#ifdef __NetBSD__
            if (nb_old)
                kinfo = NULL;
#endif
            siginfo_from_kernel(&si, sig, kinfo);
            act.sa_sigaction(sig, &si, kuc);
        } else {
            act.sa_handler(sig);
        }
    }
out:
#ifdef __NetBSD__
    /* Back to the interrupted code, with the registers and the signal
     * mask of the kernel's context. */
    if (!nb_old) {
        bsd_call1(SYS_setcontext, kuc);
        _exit(128 + sig);
    }
#else
    (void)kinfo;
    (void)kuc;
#endif
}

/* Set or get the action of a signal. The kernel calls bsd_handler for
 * each handler. */
int
sigaction(int sig, const struct sigaction *act, struct sigaction *oact)
{
    struct bsd_sigaction k, ok;
    long                 r;

    if (sig <= 0 || sig >= _NSIG) {
        errno = EINVAL;
        return -1;
    }
    memset(&k, 0, sizeof(k));
    memset(&ok, 0, sizeof(ok));
    if (act) {
        bsd_sigset_t m;
        if (sig == SIGKILL || sig == SIGSTOP) {
            errno = EINVAL;
            return -1;
        }
        if (act->sa_handler == SIG_DFL || act->sa_handler == SIG_IGN)
            k.handler = (void (*)(int, void *, void *))(uintptr_t)act->sa_handler;
        else
            k.handler = bsd_handler;
        __bsd_set_to_kernel(&m, &act->sa_mask);
#ifdef __OpenBSD__
        k.mask = m.bits[0];
#else
        k.mask = m;
#endif
        k.flags = K_SA_SIGINFO;
        if (act->sa_flags & SA_ONSTACK)
            k.flags |= K_SA_ONSTACK;
        if (act->sa_flags & SA_RESETHAND)
            k.flags |= K_SA_RESETHAND;
        if (act->sa_flags & SA_RESTART)
            k.flags |= K_SA_RESTART;
        if (act->sa_flags & SA_NODEFER)
            k.flags |= K_SA_NODEFER;
        if (act->sa_flags & SA_NOCLDWAIT)
            k.flags |= K_SA_NOCLDWAIT;
        if (act->sa_flags & SA_NOCLDSTOP)
            k.flags |= K_SA_NOCLDSTOP;
    }
#if defined(__NetBSD__)
    if (NB(2, 0)) {
        r = bsd_call5(SYS_sigaction_sigtramp, sig, act ? &k : NULL, oact ? &ok : NULL, nb_tramp, 2);
    } else {
        nb_old = 1;
        r = bsd_call3(SYS_sigaction14, sig, act ? &k : NULL, oact ? &ok : NULL);
    }
#else
    r = bsd_call3(SYS_sigaction, sig, act ? &k : NULL, oact ? &ok : NULL);
#endif
    if (r < 0)
        return -1;
    if (oact) {
        if (ok.handler == bsd_handler) {
            *oact = actions[sig];
        } else {
            bsd_sigset_t m;
            memset(oact, 0, sizeof(*oact));
            oact->sa_handler = (void (*)(int))(uintptr_t)ok.handler;
#ifdef __OpenBSD__
            memset(&m, 0, sizeof(m));
            m.bits[0] = ok.mask;
#else
            m = ok.mask;
#endif
            __bsd_set_from_kernel(&oact->sa_mask, &m);
            if (ok.flags & K_SA_RESETHAND)
                oact->sa_flags |= SA_RESETHAND;
            if (ok.flags & K_SA_RESTART)
                oact->sa_flags |= SA_RESTART;
            if (ok.flags & K_SA_ONSTACK)
                oact->sa_flags |= SA_ONSTACK;
            if (ok.flags & K_SA_NODEFER)
                oact->sa_flags |= SA_NODEFER;
        }
    }
    if (act)
        actions[sig] = *act;
    return 0;
}

/* Change or get the signal mask. */
int
sigprocmask(int how, const sigset_t *set, sigset_t *oset)
{
    bsd_sigset_t k, ok;
    int          khow;

    switch (how) {
    case SIG_BLOCK:
        khow = 1;
        break;
    case SIG_UNBLOCK:
        khow = 2;
        break;
    case SIG_SETMASK:
        khow = 3;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    memset(&k, 0, sizeof(k));
    memset(&ok, 0, sizeof(ok));
    if (set)
        __bsd_set_to_kernel(&k, set);
#ifdef __OpenBSD__
    {
        /* The mask goes in by value, and the old mask comes back as the
         * result. With no set, block no signals. */
        long r;
        errno = 0;
        r = bsd_call2(SYS_sigprocmask, set ? khow : 1, (long)k.bits[0]);
        if (r == -1 && errno)
            return -1;
        ok.bits[0] = (uint32_t)r;
    }
#else
    if (bsd_call3(SYS_sigprocmask, khow, set ? &k : NULL, &ok) < 0)
        return -1;
#endif
    if (oset)
        __bsd_set_from_kernel(oset, &ok);
    return 0;
}

/* Get the pending signals. */
int
sigpending(sigset_t *set)
{
    bsd_sigset_t k;
    memset(&k, 0, sizeof(k));
#ifdef __OpenBSD__
    k.bits[0] = (uint32_t)bsd_call0(SYS_sigpending);
#else
    if (bsd_call1(SYS_sigpending, &k) < 0)
        return -1;
#endif
    __bsd_set_from_kernel(set, &k);
    return 0;
}

/* Set the signal mask and wait for a signal. */
int
sigsuspend(const sigset_t *set)
{
    bsd_sigset_t k;
    __bsd_set_to_kernel(&k, set);
#ifdef __OpenBSD__
    return (int)bsd_call1(SYS_sigsuspend, (long)k.bits[0]);
#else
    return (int)bsd_call1(SYS_sigsuspend, &k);
#endif
}

/* The kernel stack_t. */
struct bsd_stack {
    void  *ss_sp;
    size_t ss_size;
    int    ss_flags;
};

/* Set or get the alternative signal stack. */
int
sigaltstack(const stack_t * restrict ss, stack_t * restrict oss)
{
    struct bsd_stack k, ok;
    memset(&ok, 0, sizeof(ok));
    if (ss) {
        k.ss_sp = ss->ss_sp;
        k.ss_size = ss->ss_size;
        k.ss_flags = (ss->ss_flags & SS_DISABLE) ? K_SS_DISABLE : 0;
    }
    if (bsd_call2(SYS_sigaltstack, ss ? &k : NULL, oss ? &ok : NULL) < 0)
        return -1;
    if (oss) {
        oss->ss_sp = ok.ss_sp;
        oss->ss_size = ok.ss_size;
        oss->ss_flags = 0;
        if (ok.ss_flags & K_SS_ONSTACK)
            oss->ss_flags |= SS_ONSTACK;
        if (ok.ss_flags & K_SS_DISABLE)
            oss->ss_flags |= SS_DISABLE;
    }
    return 0;
}

/* Send a signal with a value. FreeBSD 7 and later send the value; the
 * other systems send the signal with kill. */
int
sigqueue(pid_t pid, int sig, const union sigval value)
{
#ifdef __FreeBSD__
    if (FB(700000))
        return (int)bsd_call3(456, pid, sig, value.sival_ptr);
#endif
    (void)value;
    return kill(pid, sig);
}
