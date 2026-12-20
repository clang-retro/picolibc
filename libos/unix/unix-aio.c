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
#include <aio.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

/*
 * Asynchronous I/O for all the UNIX layers and DOS. Each operation is
 * done at once with pread, pwrite or fsync, so it is complete when the
 * call returns.
 */

/* Do one asynchronous operation at once and keep its result in cb. */
static int
aio_do(struct aiocb *cb, int op)
{
    ssize_t r;
    if (op == LIO_READ)
        r = pread(cb->aio_fildes, (void *)cb->aio_buf, cb->aio_nbytes, cb->aio_offset);
    else if (op == LIO_WRITE)
        r = pwrite(cb->aio_fildes, (const void *)cb->aio_buf, cb->aio_nbytes, cb->aio_offset);
    else
        r = 0;
    cb->__aio_return = r;
    cb->__aio_error = r < 0 ? errno : 0;
    if (cb->aio_sigevent.sigev_notify == SIGEV_SIGNAL)
        raise(cb->aio_sigevent.sigev_signo);
    return 0;
}

/* Start an asynchronous read. The read is complete when the call
 * returns. */
int
aio_read(struct aiocb *cb)
{
    return aio_do(cb, LIO_READ);
}

/* Start an asynchronous write. The write is complete when the call
 * returns. */
int
aio_write(struct aiocb *cb)
{
    return aio_do(cb, LIO_WRITE);
}

/* Return the errno value of an operation, or 0. */
int
aio_error(const struct aiocb *cb)
{
    return cb->__aio_error;
}

/* Return the result of an operation. */
ssize_t
aio_return(struct aiocb *cb)
{
    return cb->__aio_return;
}

/* Cancel operations. All operations are always complete. */
int
aio_cancel(int fd, struct aiocb *cb)
{
    (void)fd;
    (void)cb;
    return AIO_ALLDONE;
}

/* Write the changed data of a file to the disk. */
int
aio_fsync(int op, struct aiocb *cb)
{
    int r = op == O_SYNC ? fsync(cb->aio_fildes) : fdatasync(cb->aio_fildes);
    cb->__aio_return = r;
    cb->__aio_error = r < 0 ? errno : 0;
    return 0;
}

/* Wait for operations. All operations are always complete. */
int
aio_suspend(const struct aiocb * const list[], int n, const struct timespec *timeout)
{
    (void)list;
    (void)n;
    (void)timeout;
    return 0;
}

/* Do a list of operations. */
int
lio_listio(int mode, struct aiocb * restrict const list[restrict], int n,
           struct sigevent * restrict ev)
{
    int i, failed = 0;
    for (i = 0; i < n; i++) {
        if (!list[i])
            continue;
        aio_do(list[i], list[i]->aio_lio_opcode);
        if (list[i]->__aio_error)
            failed = 1;
    }
    if (mode == LIO_NOWAIT && ev && ev->sigev_notify == SIGEV_SIGNAL)
        raise(ev->sigev_signo);
    if (failed) {
        errno = EIO;
        return -1;
    }
    return 0;
}
