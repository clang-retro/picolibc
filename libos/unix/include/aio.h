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

#ifndef _AIO_H_
#define _AIO_H_

#include <sys/cdefs.h>
#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

_BEGIN_STD_C

/*
 * Asynchronous I/O. This library does each operation at once, when the
 * program starts it, so an operation is always complete when the start
 * call returns.
 */

/* An I/O control block. */
struct aiocb {
    int             aio_fildes;     /* file descriptor */
    off_t           aio_offset;     /* file offset */
    volatile void  *aio_buf;        /* buffer */
    size_t          aio_nbytes;     /* number of bytes */
    int             aio_reqprio;    /* priority change */
    struct sigevent aio_sigevent;   /* notification */
    int             aio_lio_opcode; /* operation for lio_listio */
    int             __aio_error;    /* errno value of the operation */
    ssize_t         __aio_return;   /* result of the operation */
};

#define AIO_CANCELED    0 /* the operations were cancelled */
#define AIO_NOTCANCELED 1 /* some operations were not cancelled */
#define AIO_ALLDONE     2 /* all the operations were complete */

#define LIO_WAIT        0 /* lio_listio waits */
#define LIO_NOWAIT      1 /* lio_listio does not wait */

#define LIO_READ        0 /* read */
#define LIO_WRITE       1 /* write */
#define LIO_NOP         2 /* do nothing */

int     aio_cancel(int, struct aiocb *);
int     aio_error(const struct aiocb *);
int     aio_fsync(int, struct aiocb *);
int     aio_read(struct aiocb *);
ssize_t aio_return(struct aiocb *);
int     aio_suspend(const struct aiocb     *const[], int, const struct timespec *);
int     aio_write(struct aiocb *);
int lio_listio(int, struct aiocb * __restrict const[__restrict], int, struct sigevent * __restrict);

_END_STD_C

#endif /* _AIO_H_ */
