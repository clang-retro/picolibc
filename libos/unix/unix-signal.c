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
#include <signal.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

/*
 * The signal calls that use sigaction and sigprocmask from the OS layer.
 */

/* Set the handler of sig with sigaction and the given flags. Returns the
 * old handler, or SIG_ERR. */
static _sig_func_ptr
set_handler(int sig, _sig_func_ptr func, int flags)
{
    struct sigaction sa, old;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = func;
    sa.sa_flags = flags;
    sigemptyset(&sa.sa_mask);
    if (sigaction(sig, &sa, &old) < 0)
        return SIG_ERR;
    return old.sa_handler;
}

/* Set a handler that stays installed, with restarted system calls. */
_sig_func_ptr
signal(int sig, _sig_func_ptr func)
{
    return set_handler(sig, func, SA_RESTART);
}

/* The XSI name of the BSD signal call. */
_sig_func_ptr
bsd_signal(int sig, _sig_func_ptr func)
{
    return set_handler(sig, func, SA_RESTART);
}

/* Send sig to this process. */
int
raise(int sig)
{
    return kill(getpid(), sig);
}

/* Send sig to the process group pgrp. */
int
killpg(pid_t pgrp, int sig)
{
    if (pgrp <= 1) {
        errno = EINVAL;
        return -1;
    }
    return kill(-pgrp, sig);
}

/* Block or unblock (how) the one signal sig. */
static int
mask_one(int how, int sig)
{
    sigset_t s;
    if (sig <= 0 || sig >= _NSIG) {
        errno = EINVAL;
        return -1;
    }
    sigemptyset(&s);
    sigaddset(&s, sig);
    return sigprocmask(how, &s, NULL);
}

/* Add sig to the signal mask. */
int
sighold(int sig)
{
    return mask_one(SIG_BLOCK, sig);
}

/* Remove sig from the signal mask. */
int
sigrelse(int sig)
{
    return mask_one(SIG_UNBLOCK, sig);
}

/* Ignore sig. */
int
sigignore(int sig)
{
    return set_handler(sig, SIG_IGN, 0) == SIG_ERR ? -1 : 0;
}

/* Remove sig from the signal mask and wait for a signal. */
int
sigpause(int sig)
{
    sigset_t s;
    if (sigprocmask(SIG_BLOCK, NULL, &s) < 0)
        return -1;
    if (sig <= 0 || sig >= _NSIG) {
        errno = EINVAL;
        return -1;
    }
    sigdelset(&s, sig);
    return sigsuspend(&s);
}

/* The System V sigset: SIG_HOLD blocks the signal, another value sets the
 * handler and unblocks the signal. Returns the old disposition. */
_sig_func_ptr
sigset(int sig, _sig_func_ptr func)
{
    sigset_t      s;
    _sig_func_ptr old;
    int           held;

    if (sigprocmask(SIG_BLOCK, NULL, &s) < 0)
        return SIG_ERR;
    held = sigismember(&s, sig);
    if (func == SIG_HOLD) {
        struct sigaction cur;
        if (sigaction(sig, NULL, &cur) < 0 || sighold(sig) < 0)
            return SIG_ERR;
        return held ? SIG_HOLD : cur.sa_handler;
    }
    old = set_handler(sig, func, 0);
    if (old == SIG_ERR || sigrelse(sig) < 0)
        return SIG_ERR;
    return held ? SIG_HOLD : old;
}

/* Set whether sig interrupts system calls (flag nonzero) or restarts
 * them. */
int
siginterrupt(int sig, int flag)
{
    struct sigaction sa;
    if (sigaction(sig, NULL, &sa) < 0)
        return -1;
    if (flag)
        sa.sa_flags &= ~SA_RESTART;
    else
        sa.sa_flags |= SA_RESTART;
    return sigaction(sig, &sa, NULL);
}

/* The old BSD form of sigaltstack. The size of the new stack is not
 * known, so it is SIGSTKSZ. */
int
sigstack(struct sigstack *ss, struct sigstack *oss)
{
    stack_t s, os;
    if (ss) {
        s.ss_sp = (char *)ss->ss_sp - SIGSTKSZ;
        s.ss_size = SIGSTKSZ;
        s.ss_flags = 0;
    }
    if (sigaltstack(ss ? &s : NULL, &os) < 0)
        return -1;
    if (oss) {
        oss->ss_sp = (char *)os.ss_sp + os.ss_size;
        oss->ss_onstack = (os.ss_flags & SS_ONSTACK) != 0;
    }
    return 0;
}

/* Wait until the process is sent a signal. */
int
pause(void)
{
    sigset_t s;
    if (sigprocmask(SIG_BLOCK, NULL, &s) < 0)
        return -1;
    return sigsuspend(&s);
}

/* The signal that the handler of sigtimedwait saw. */
static volatile sig_atomic_t caught_sig;
static siginfo_t             caught_info;

/* The handler that sigtimedwait installs. */
static void
catch_sig(int sig, siginfo_t *info, void *uc)
{
    (void)uc;
    if (!caught_sig) {
        caught_sig = sig;
        if (info)
            caught_info = *info;
        else {
            memset(&caught_info, 0, sizeof(caught_info));
            caught_info.si_signo = sig;
        }
    }
}

/*
 * Wait for one of the signals in set, which the caller must block. The
 * kernels do not have this call, so this function installs a handler
 * for each signal in set and waits with sigsuspend. A NULL timeout
 * waits forever.
 */
int
sigtimedwait(const sigset_t * restrict set, siginfo_t * restrict info,
             const struct timespec * restrict timeout)
{
    struct sigaction sa, old[_NSIG];
    sigset_t         mask, wait_mask;
    struct itimerval it, oit;
    int              sig, r = -1, timer = 0;

    if (sigprocmask(SIG_BLOCK, NULL, &mask) < 0)
        return -1;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = catch_sig;
    sa.sa_flags = SA_SIGINFO;
    sa.sa_mask = *set;
    caught_sig = 0;
    for (sig = 1; sig < _NSIG; sig++)
        if (sigismember(set, sig))
            sigaction(sig, &sa, &old[sig]);
    wait_mask = mask;
    for (sig = 1; sig < _NSIG; sig++)
        if (sigismember(set, sig))
            sigdelset(&wait_mask, sig);
    if (timeout) {
        if (timeout->tv_sec || timeout->tv_nsec) {
            /* SIGALRM ends the wait at the deadline. */
            memset(&it, 0, sizeof(it));
            it.it_value.tv_sec = timeout->tv_sec;
            it.it_value.tv_usec = (timeout->tv_nsec + 999) / 1000;
            if (!sigismember(set, SIGALRM)) {
                sigaction(SIGALRM, &sa, &old[SIGALRM]);
                sigdelset(&wait_mask, SIGALRM);
            }
            setitimer(ITIMER_REAL, &it, &oit);
            timer = 1;
        }
    }
    for (;;) {
        if (timeout && !timer) {
            /* A zero timeout: a pending signal is delivered at once when
             * it is unblocked. */
            sigprocmask(SIG_SETMASK, &wait_mask, NULL);
            sigprocmask(SIG_SETMASK, &mask, NULL);
        } else {
            sigsuspend(&wait_mask);
        }
        if (caught_sig && sigismember(set, caught_sig)) {
            r = caught_sig;
            break;
        }
        if (timeout && (!timer || caught_sig == SIGALRM)) {
            errno = EAGAIN;
            break;
        }
        caught_sig = 0;
    }
    if (timer) {
        memset(&it, 0, sizeof(it));
        setitimer(ITIMER_REAL, &it, NULL);
        if (!sigismember(set, SIGALRM))
            sigaction(SIGALRM, &old[SIGALRM], NULL);
    }
    for (sig = 1; sig < _NSIG; sig++)
        if (sigismember(set, sig))
            sigaction(sig, &old[sig], NULL);
    if (r > 0 && info)
        *info = caught_info;
    return r;
}

/* Wait for one of the signals in set. */
int
sigwaitinfo(const sigset_t * restrict set, siginfo_t * restrict info)
{
    return sigtimedwait(set, info, NULL);
}

/* Wait for one of the signals in set, and put its number in *sig. */
int
sigwait(const sigset_t * restrict set, int * restrict sig)
{
    int r = sigtimedwait(set, NULL, NULL);
    if (r < 0)
        return errno;
    *sig = r;
    return 0;
}
