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

#include "svr4.h"
#include <string.h>
#include <unistd.h>

/*
 * Signals on IRIX and Solaris. picolibc numbers the signals as 4.4BSD
 * does; the SVR4 kernels number some of them in another way. The library
 * catches each signal with its own handler (svr4_sigtramp), which calls
 * the handler of the program with picolibc's numbers and siginfo_t, and
 * then returns to the interrupted code with setcontext, as the SVR4 C
 * libraries do.
 */

/* SVR4 signal number of each picolibc signal (0: none). */
static const unsigned char sig_to_k[_NSIG] = {
    [SIGHUP] = 1,   [SIGINT] = 2,     [SIGQUIT] = 3,  [SIGILL] = 4,    [SIGTRAP] = 5,
    [SIGABRT] = 6,  [SIGEMT] = 7,     [SIGFPE] = 8,   [SIGKILL] = 9,   [SIGBUS] = 10,
    [SIGSEGV] = 11, [SIGSYS] = 12,    [SIGPIPE] = 13, [SIGALRM] = 14,  [SIGTERM] = 15,
    [SIGUSR1] = 16, [SIGUSR2] = 17,   [SIGCHLD] = 18, [SIGWINCH] = 20, [SIGURG] = 21,
    [SIGIO] = 22,   [SIGSTOP] = 23,   [SIGTSTP] = 24, [SIGCONT] = 25,  [SIGTTIN] = 26,
    [SIGTTOU] = 27, [SIGVTALRM] = 28, [SIGPROF] = 29, [SIGXCPU] = 30,  [SIGXFSZ] = 31,
#if SVR4_SOLARIS
    [SIGLOST] = 37,
#endif
};

/* Change a picolibc signal number to the SVR4 number. */
int
__svr4_sig_to_kernel(int sig)
{
    if (sig <= 0 || sig >= _NSIG)
        return 0;
    return sig_to_k[sig];
}

/* Change an SVR4 signal number to the picolibc number. */
int
__svr4_sig_from_kernel(int ksig)
{
    int sig;
    for (sig = 1; sig < _NSIG; sig++)
        if (sig_to_k[sig] == ksig)
            return sig;
    return 0;
}

/* Change a picolibc signal set to the SVR4 set. */
void
__svr4_set_to_kernel(svr4_sigset_t *k, const sigset_t *s)
{
    int sig;
    memset(k, 0, sizeof(*k));
    for (sig = 1; sig < _NSIG; sig++)
        if (sigismember(s, sig)) {
            int ks = sig_to_k[sig];
            if (ks)
                k->bits[(ks - 1) / 32] |= (uint32_t)1 << ((ks - 1) % 32);
        }
}

/* Change an SVR4 signal set to the picolibc set. */
void
__svr4_set_from_kernel(sigset_t *s, const svr4_sigset_t *k)
{
    int sig;
    sigemptyset(s);
    for (sig = 1; sig < _NSIG; sig++) {
        int ks = sig_to_k[sig];
        if (ks && (k->bits[(ks - 1) / 32] & ((uint32_t)1 << ((ks - 1) % 32))))
            sigaddset(s, sig);
    }
}

/* Fill a picolibc siginfo_t from the kernel siginfo_t. */
void
__svr4_siginfo_from_kernel(siginfo_t *si, const struct svr4_siginfo *k)
{
    memset(si, 0, sizeof(*si));
    si->si_signo = __svr4_sig_from_kernel(k->si_signo);
    si->si_errno = k->si_errno;
    if (k->si_code <= 0) {
        /* Sent by a process: SI_USER is 0, the others are negative. */
        si->si_code = k->si_code == 0 ? SI_USER : SI_QUEUE;
        si->si_pid = k->u.kill.pid;
        si->si_uid = (uid_t)k->u.kill.uid;
        si->si_value.sival_ptr = k->u.kill.value.p;
        return;
    }
    si->si_code = k->si_code;
    switch (k->si_signo) {
    case 18: /* SIGCHLD */
        si->si_pid = k->u.chld.pid;
        si->si_status = k->u.chld.status;
        if (k->si_code == SVR4_CLD_KILLED || k->si_code == SVR4_CLD_DUMPED
            || k->si_code == SVR4_CLD_STOPPED)
            si->si_status = __svr4_sig_from_kernel(si->si_status);
        break;
    case 4:  /* SIGILL */
    case 8:  /* SIGFPE */
    case 10: /* SIGBUS */
    case 11: /* SIGSEGV */
        si->si_addr = k->u.addr;
        break;
    }
}

/* Make a wait status from a SIGCHLD siginfo_t. */
int
__svr4_wait_status(const struct svr4_siginfo *k)
{
    int s = k->u.chld.status;
    switch (k->si_code) {
    case SVR4_CLD_EXITED:
        return (s & 0xff) << 8;
    case SVR4_CLD_KILLED:
        return __svr4_sig_from_kernel(s) & 0x7f;
    case SVR4_CLD_DUMPED:
        return (__svr4_sig_from_kernel(s) & 0x7f) | 0x80;
    case SVR4_CLD_STOPPED:
    case SVR4_CLD_TRAPPED:
        return (__svr4_sig_from_kernel(s) << 8) | 0x7f;
    case SVR4_CLD_CONTINUED:
        return 0xffff;
    }
    return 0;
}

/* The kernel struct sigaction. */
struct svr4_sigaction {
    int           sa_flags;
    void          (*sa_handler)(int, struct svr4_siginfo *, void *);
    svr4_sigset_t sa_mask;
    int           sa_resv[2];
};

#define K_SA_ONSTACK   0x00001
#define K_SA_RESETHAND 0x00002
#define K_SA_RESTART   0x00004
#define K_SA_SIGINFO   0x00008
#define K_SA_NODEFER   0x00010
#define K_SA_NOCLDWAIT 0x10000
#define K_SA_NOCLDSTOP 0x20000

/* The action that the program set for each signal. */
static struct sigaction actions[_NSIG];

/*
 * The handler of the kernel for every caught signal. On IRIX the kernel
 * calls the trampoline that sigaction gave it, with the handler in a3,
 * which this function ignores. With SA_SIGINFO the third argument is the
 * kernel's ucontext_t.
 */
void                    __svr4_sigtramp(int ksig, struct svr4_siginfo *kinfo, void *kuc);
#if SVR4_IRIX
void __irix_sigtramp(void);
#endif

/* Translate a kernel signal and call the handler that the program set. */
void
__svr4_sigtramp(int ksig, struct svr4_siginfo *kinfo, void *kuc)
{
    int              sig;
    struct sigaction act;

    /* qemu-irix sets the top bit of the signal number for this kind of
     * frame. */
    ksig &= 0xff;
    sig = __svr4_sig_from_kernel(ksig);
    act = actions[sig];
    if (act.sa_flags & SA_RESETHAND) {
        actions[sig].sa_handler = SIG_DFL;
        actions[sig].sa_flags &= ~SA_SIGINFO;
    }
    if (sig && act.sa_handler != SIG_DFL && act.sa_handler != SIG_IGN) {
        if (act.sa_flags & SA_SIGINFO) {
            siginfo_t si;
            if (kinfo) {
                __svr4_siginfo_from_kernel(&si, kinfo);
            } else {
                memset(&si, 0, sizeof(si));
                si.si_signo = sig;
                si.si_code = SI_USER;
            }
            act.sa_sigaction(sig, &si, kuc);
        } else {
            act.sa_handler(sig);
        }
    }
    /* Back to the interrupted code, with the registers and the signal
     * mask of the kernel's context. */
#if SVR4_IRIX
    svr4_call1(SYS_setcontext, kuc);
#else
    svr4_call2(SYS_setcontext, 1, kuc);
#endif
    _exit(128 + ksig);
}

/* Set or get the action of a signal. The kernel calls __svr4_sigtramp
 * for each handler. */
int
sigaction(int sig, const struct sigaction *act, struct sigaction *oact)
{
    struct svr4_sigaction k, ok;
    int                   ksig = __svr4_sig_to_kernel(sig);
    long                  r;

    if (!ksig) {
        errno = EINVAL;
        return -1;
    }
    if (act) {
        if (sig == SIGKILL || sig == SIGSTOP) {
            errno = EINVAL;
            return -1;
        }
        memset(&k, 0, sizeof(k));
        if (act->sa_handler == SIG_DFL || act->sa_handler == SIG_IGN)
            k.sa_handler = (void (*)(int, struct svr4_siginfo *, void *))(uintptr_t)act->sa_handler;
        else
            k.sa_handler = __svr4_sigtramp;
        __svr4_set_to_kernel(&k.sa_mask, &act->sa_mask);
        k.sa_flags = K_SA_SIGINFO;
        if (act->sa_flags & SA_ONSTACK)
            k.sa_flags |= K_SA_ONSTACK;
        if (act->sa_flags & SA_RESETHAND)
            k.sa_flags |= K_SA_RESETHAND;
        if (act->sa_flags & SA_RESTART)
            k.sa_flags |= K_SA_RESTART;
        if (act->sa_flags & SA_NODEFER)
            k.sa_flags |= K_SA_NODEFER;
        if (act->sa_flags & SA_NOCLDWAIT)
            k.sa_flags |= K_SA_NOCLDWAIT;
        if (act->sa_flags & SA_NOCLDSTOP)
            k.sa_flags |= K_SA_NOCLDSTOP;
    }
#if SVR4_IRIX
    r = svr4_call4(SYS_sigaction, ksig, act ? &k : NULL, oact ? &ok : NULL, __irix_sigtramp);
#else
    r = svr4_call3(SYS_sigaction, ksig, act ? &k : NULL, oact ? &ok : NULL);
#endif
    if (r < 0)
        return -1;
    if (oact) {
        if (ok.sa_handler == __svr4_sigtramp) {
            *oact = actions[sig];
        } else {
            memset(oact, 0, sizeof(*oact));
            oact->sa_handler = (void (*)(int))(uintptr_t)ok.sa_handler;
            __svr4_set_from_kernel(&oact->sa_mask, &ok.sa_mask);
            if (ok.sa_flags & K_SA_RESETHAND)
                oact->sa_flags |= SA_RESETHAND;
            if (ok.sa_flags & K_SA_RESTART)
                oact->sa_flags |= SA_RESTART;
            if (ok.sa_flags & K_SA_ONSTACK)
                oact->sa_flags |= SA_ONSTACK;
            if (ok.sa_flags & K_SA_NODEFER)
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
    svr4_sigset_t k, ok;
    int           khow;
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
    if (set)
        __svr4_set_to_kernel(&k, set);
    if (svr4_call3(SYS_sigprocmask, khow, set ? &k : NULL, oset ? &ok : NULL) < 0)
        return -1;
    if (oset)
        __svr4_set_from_kernel(oset, &ok);
    return 0;
}

/* Get the pending signals. */
int
sigpending(sigset_t *set)
{
    svr4_sigset_t k;
    long          r;
#if SVR4_SOLARIS
    r = svr4_call2(SYS_sigpending, 1, &k);
#else
    r = svr4_call1(SYS_sigpending, &k);
#endif
    if (r < 0)
        return -1;
    __svr4_set_from_kernel(set, &k);
    return 0;
}

/* Set the signal mask and wait for a signal. */
int
sigsuspend(const sigset_t *set)
{
    svr4_sigset_t k;
    __svr4_set_to_kernel(&k, set);
    return (int)svr4_call1(SYS_sigsuspend, &k);
}

/* The kernel stack_t: the size before the flags. */
struct svr4_stack {
    void  *ss_sp;
    size_t ss_size;
    int    ss_flags;
};

/* Set or get the alternative signal stack. */
int
sigaltstack(const stack_t *ss, stack_t *oss)
{
    struct svr4_stack k, ok;
    if (ss) {
        k.ss_sp = ss->ss_sp;
        k.ss_size = ss->ss_size;
        k.ss_flags = ss->ss_flags;
    }
    if (svr4_call2(SYS_sigaltstack, ss ? &k : NULL, oss ? &ok : NULL) < 0)
        return -1;
    if (oss) {
        oss->ss_sp = ok.ss_sp;
        oss->ss_size = ok.ss_size;
        oss->ss_flags = ok.ss_flags;
    }
    return 0;
}

/* Send a signal to a process or a process group. */
int
kill(pid_t pid, int sig)
{
    int ksig = 0;
    if (sig != 0) {
        ksig = __svr4_sig_to_kernel(sig);
        if (!ksig) {
            errno = EINVAL;
            return -1;
        }
    }
    return (int)svr4_call2(SVR4(1037, 37), pid, ksig);
}

/* Send a signal with a value. */
int
sigqueue(pid_t pid, int sig, const union sigval value)
{
    int ksig = __svr4_sig_to_kernel(sig);
    if (sig != 0 && !ksig) {
        errno = EINVAL;
        return -1;
    }
    if (svr4_call3(SYS_sigqueue, pid, ksig, value.sival_ptr) == 0)
        return 0;
    if (errno != ENOSYS)
        return -1;
    return kill(pid, sig);
}
