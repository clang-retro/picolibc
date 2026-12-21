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
 * The destructors of C++ thread_local objects. On AIX, clang registers
 * each one with __pt_atexit_np. The user-level threads of libos/unix
 * keep a list for each thread (__cxa_thread_atexit_impl): the
 * destructors of a thread run when it ends, and those of the main thread
 * when the program ends, the last one registered first.
 */

#include <stdlib.h>
#include <sys/features.h>

#ifdef __PICOLIBC_UNIX_THREADS
int __cxa_thread_atexit_impl(void (*fn)(void *), void *obj, void *dso);
#define register_dtor(fn, obj) __cxa_thread_atexit_impl(fn, obj, NULL)
#else
int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
#define register_dtor(fn, obj) __cxa_atexit(fn, obj, NULL)
#endif
int __pt_atexit_np(int flags, int (*func)(int, ...), ...);

/* Calls the destructor stub func that clang made. */
static void
call_stub(void *func)
{
    ((int (*)(int, ...))func)(0);
}

/* Registers the destructor stub func of a thread_local object. flags must
   be 0. Returns 0, or -1 if there is no space. */
int
__pt_atexit_np(int flags, int (*func)(int, ...), ...)
{
    (void)flags;
    return register_dtor(call_stub, (void *)func) ? -1 : 0;
}
