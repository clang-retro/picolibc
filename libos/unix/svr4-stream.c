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
#include <stropts.h>

/*
 * STREAMS messages on IRIX and Solaris. struct strbuf has the same
 * layout as the kernel's.
 */

/* Get the next message from a stream. */
int
getmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict flags)
{
    return (int)svr4_call4(SYS_getmsg, fd, ctl, data, flags);
}

/* Send a message on a stream. */
int
putmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int flags)
{
    return (int)svr4_call4(SYS_putmsg, fd, ctl, data, flags);
}

/* Get the next message from a stream, with its priority band. */
int
getpmsg(int fd, struct strbuf * restrict ctl, struct strbuf * restrict data, int * restrict band,
        int * restrict flags)
{
    return (int)svr4_call5(SYS_getpmsg, fd, ctl, data, band, flags);
}

/* Send a message on a stream, in a priority band. */
int
putpmsg(int fd, const struct strbuf *ctl, const struct strbuf *data, int band, int flags)
{
    return (int)svr4_call5(SYS_putpmsg, fd, ctl, data, band, flags);
}

/* Return 1 if fd is a STREAMS file: the I_CANPUT request works only on
 * a stream. */
int
isastream(int fd)
{
    long r = svr4_call3(SYS_ioctl, fd, ('S' << 8) | 34, 0);
    if (r >= 0)
        return 1;
    return errno == EBADF ? -1 : 0;
}

/* Attach a stream to a name in the file system. This needs the namefs
 * file system, which this library does not use. */
int
fattach(int fd, const char *path)
{
    (void)fd;
    (void)path;
    errno = ENOSYS;
    return -1;
}

/* Detach a stream from a name. */
int
fdetach(const char *path)
{
    (void)path;
    errno = ENOSYS;
    return -1;
}
