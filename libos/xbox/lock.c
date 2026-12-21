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
#include <sys/lock.h>

/*
 * The C library locks on kernel mutants. A mutant may be taken again by
 * the thread that holds it, so each lock is recursive. A lock that is
 * zero (a static lock) gets its mutant on first use.
 */

__xbox_handle
__xbox_mutex_of(__xbox_handle volatile *h)
{
    __xbox_handle m = __atomic_load_n(h, __ATOMIC_ACQUIRE);
    if (m)
        return m;
    if (!__XBOX_SUCCESS(NtCreateMutant(&m, NULL, 0)))
        return 0;
    __xbox_handle none = 0;
    if (!__atomic_compare_exchange_n(h, &none, m, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        /* Another thread made it first. */
        NtClose(m);
        m = none;
    }
    return m;
}

#ifndef __SINGLE_THREAD

struct __lock {
    __xbox_handle volatile mutant;
};

struct __lock __lock___libc_recursive_mutex;

/* Make a lock. Its mutant is made on first use. */
void
__retarget_lock_init(_LOCK_T *lock)
{
    *lock = calloc(1, sizeof(struct __lock));
}

/* Make a recursive lock: the same as any lock. */
void
__retarget_lock_init_recursive(_LOCK_T *lock)
{
    __retarget_lock_init(lock);
}

/* Free a lock and its mutant. */
void
__retarget_lock_close(_LOCK_T lock)
{
    if (lock && lock != &__lock___libc_recursive_mutex) {
        if (lock->mutant)
            NtClose(lock->mutant);
        free(lock);
    }
}

/* Free a recursive lock. */
void
__retarget_lock_close_recursive(_LOCK_T lock)
{
    __retarget_lock_close(lock);
}

/* Take a lock; wait while another thread holds it. */
void __no_thread_safety_analysis
__retarget_lock_acquire(_LOCK_T lock)
{
    if (lock) {
        __xbox_handle m = __xbox_mutex_of(&lock->mutant);
        if (m)
            NtWaitForSingleObject(m, 0, NULL);
    }
}

/* Take a recursive lock. */
void __no_thread_safety_analysis
__retarget_lock_acquire_recursive(_LOCK_T lock)
{
    __retarget_lock_acquire(lock);
}

/* Release a lock. */
void __no_thread_safety_analysis
__retarget_lock_release(_LOCK_T lock)
{
    if (lock && lock->mutant)
        NtReleaseMutant(lock->mutant, NULL);
}

/* Release a recursive lock. */
void __no_thread_safety_analysis
__retarget_lock_release_recursive(_LOCK_T lock)
{
    __retarget_lock_release(lock);
}

#endif /* !__SINGLE_THREAD */
