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

#include "local-msdos.h"
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

/* The programs that posix_spawn ran to their end without the process
 * kernel, and that waitpid did not give yet. A process ID of 0 marks a
 * free entry. */
#define DONE_MAX 8
static struct {
    pid_t pid;
    int   status;
} done[DONE_MAX];
static pid_t done_pid;

/* Record a program that ended. See local-msdos.h. */
pid_t
__msdos_spawn_done(int status)
{
    for (int i = 0; i < DONE_MAX; i++)
        if (!done[i].pid) {
            /* IDs 2 to 5Fh, as the children of the kernel have. */
            done_pid = done_pid >= 0x5f || done_pid < 2 ? 2 : done_pid + 1;
            done[i].pid = done_pid;
            done[i].status = status;
            return done_pid;
        }
    return -1;
}

/* Give the first recorded program that PID matches (-1 or less, or 0, for
 * any): its wait status in *STATUS. Returns its process ID, or 0. */
static pid_t
reap_done(pid_t pid, int *status)
{
    for (int i = 0; i < DONE_MAX; i++)
        if (done[i].pid && (pid <= 0 || done[i].pid == pid)) {
            pid_t p = done[i].pid;
            if (status)
                *status = done[i].status;
            done[i].pid = 0;
            return p;
        }
    return 0;
}

/* Child processes exist only in a session of the process kernel of
 * dos-sdk (kernel.c), or as programs that posix_spawn ran to their end
 * without the kernel; else there are none. pid 0 and pid < -1 mean any
 * child. A signal that runs no handler does not stop the wait. */
pid_t
waitpid(pid_t pid, int *status, int options)
{
    pid_t p = reap_done(pid, status);
    if (p)
        return p;
#ifdef __MSDOS_KERNEL
    if (__msdos_ksession) {
        for (;;) {
            uint16_t bx = (uint16_t)(pid > 0 ? pid : -1);
            uint16_t cx = (options & WNOHANG) ? 1 : 0, dx = 0;
            unsigned handlers = __msdos_sig_count;
            int      r = __msdos_kernel_call(__MSDOS_KWAIT, &bx, &cx, &dx);
            if (r < 0 && errno == EINTR && handlers == __msdos_sig_count)
                continue;
            if (r > 0 && status)
                *status = (int)dx;
            return r;
        }
    }
#endif
    (void)pid;
    (void)status;
    (void)options;
    errno = ECHILD;
    return -1;
}
