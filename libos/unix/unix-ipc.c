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
#include <limits.h>
#include <mqueue.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * ftok, shm_open, POSIX message queues and asynchronous I/O for all the
 * UNIX layers. They use only files.
 */

/* Make an IPC key from the inode of path and id. */
key_t
ftok(const char *path, int id)
{
    struct stat st;
    if (stat(path, &st) < 0)
        return (key_t)-1;
    return (key_t)(((unsigned long)(id & 0xff) << 24) | ((unsigned long)(st.st_dev & 0xff) << 16)
                   | ((unsigned long)st.st_ino & 0xffff));
}

/* Open a shared memory object: a file in /tmp. */
int
shm_open(const char *name, int oflag, mode_t mode)
{
    char path[PATH_MAX];
    int  fd;
    if (__unix_ipc_path("shm", name, path, sizeof(path)) < 0)
        return -1;
    fd = open(path, oflag, mode);
    if (fd >= 0)
        fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fd;
}

/* Remove a shared memory object. */
int
shm_unlink(const char *name)
{
    char path[PATH_MAX];
    if (__unix_ipc_path("shm", name, path, sizeof(path)) < 0)
        return -1;
    return unlink(path);
}

/*
 * A message queue file starts with a header. After the header are
 * mq_maxmsg slots. Each slot has the priority (or -1 if it is free), the
 * length and mq_msgsize bytes of data. Every change locks the header
 * with fcntl. A process that must wait checks the queue again after
 * 10 ms.
 */

#define MQ_MAGIC   0x6d710001L
#define MQ_POLL_NS 10000000L

struct mq_head {
    long magic;
    long maxmsg;
    long msgsize;
    long curmsgs;
    long seq; /* the order of messages that have the same priority */
};

struct mq_slot {
    long prio;
    long len;
    long seq;
};

struct __mq {
    int  fd;
    long flags; /* O_NONBLOCK */
};

/* Lock (F_WRLCK) or unlock (F_UNLCK) the header of the queue. */
static int
mq_lock(mqd_t q, short type)
{
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = type;
    fl.l_whence = SEEK_SET;
    fl.l_len = sizeof(struct mq_head);
    while (fcntl(q->fd, F_SETLKW, &fl) < 0)
        if (errno != EINTR)
            return -1;
    return 0;
}

/* Read the header of the queue. */
static int
mq_head(mqd_t q, struct mq_head *h)
{
    if (pread(q->fd, h, sizeof(*h), 0) != (ssize_t)sizeof(*h) || h->magic != MQ_MAGIC) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

/* Return the file offset of slot i. */
static off_t
mq_slot_off(const struct mq_head *h, long i)
{
    return (off_t)sizeof(*h) + (off_t)i * (off_t)(sizeof(struct mq_slot) + (size_t)h->msgsize);
}

/* Open or make a message queue. */
mqd_t
mq_open(const char *name, int oflag, ...)
{
    char           path[PATH_MAX];
    mode_t         mode = 0;
    struct mq_attr def = { 0, 10, 8192, 0 }, *attr = NULL;
    int            fd;
    mqd_t          q;

    if (oflag & O_CREAT) {
        va_list ap;
        va_start(ap, oflag);
        mode = (mode_t)va_arg(ap, int);
        attr = va_arg(ap, struct mq_attr *);
        va_end(ap);
        if (attr && (attr->mq_maxmsg <= 0 || attr->mq_msgsize <= 0)) {
            errno = EINVAL;
            return (mqd_t)-1;
        }
    }
    if (!attr)
        attr = &def;
    if (__unix_ipc_path("mq", name, path, sizeof(path)) < 0)
        return (mqd_t)-1;
    q = malloc(sizeof(*q));
    if (!q) {
        errno = ENOSPC;
        return (mqd_t)-1;
    }
    fd = open(path, (oflag & (O_CREAT | O_EXCL)) | O_RDWR, mode);
    if (fd < 0) {
        free(q);
        return (mqd_t)-1;
    }
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    q->fd = fd;
    q->flags = oflag & O_NONBLOCK;
    if (oflag & O_CREAT) {
        struct mq_head h;
        mq_lock(q, F_WRLCK);
        if (pread(fd, &h, sizeof(h), 0) != (ssize_t)sizeof(h)) {
            /* This process made the queue: write the header and mark
             * all the slots free. */
            struct mq_slot s = { -1, 0, 0 };
            long           i;
            h.magic = MQ_MAGIC;
            h.maxmsg = attr->mq_maxmsg;
            h.msgsize = attr->mq_msgsize;
            h.curmsgs = 0;
            h.seq = 0;
            pwrite(fd, &h, sizeof(h), 0);
            for (i = 0; i < h.maxmsg; i++)
                pwrite(fd, &s, sizeof(s), mq_slot_off(&h, i));
            ftruncate(fd, mq_slot_off(&h, h.maxmsg));
        }
        mq_lock(q, F_UNLCK);
    }
    return q;
}

/* Close a message queue. */
int
mq_close(mqd_t q)
{
    close(q->fd);
    free(q);
    return 0;
}

/* Remove a message queue. */
int
mq_unlink(const char *name)
{
    char path[PATH_MAX];
    if (__unix_ipc_path("mq", name, path, sizeof(path)) < 0)
        return -1;
    return unlink(path);
}

/* Get the attributes of a message queue. */
int
mq_getattr(mqd_t q, struct mq_attr *attr)
{
    struct mq_head h;
    if (mq_lock(q, F_WRLCK) < 0)
        return -1;
    if (mq_head(q, &h) < 0) {
        mq_lock(q, F_UNLCK);
        return -1;
    }
    mq_lock(q, F_UNLCK);
    attr->mq_flags = q->flags;
    attr->mq_maxmsg = h.maxmsg;
    attr->mq_msgsize = h.msgsize;
    attr->mq_curmsgs = h.curmsgs;
    return 0;
}

/* Set the O_NONBLOCK flag of a message queue. */
int
mq_setattr(mqd_t q, const struct mq_attr * restrict attr, struct mq_attr * restrict old)
{
    if (old && mq_getattr(q, old) < 0)
        return -1;
    q->flags = attr->mq_flags & O_NONBLOCK;
    return 0;
}

/* Ask for a signal when a message arrives. This is not supported. */
int
mq_notify(mqd_t q, const struct sigevent *ev)
{
    (void)q;
    (void)ev;
    /* There is no process that could send the notification. */
    errno = ENOSYS;
    return -1;
}

/* Wait 10 ms, so that other processes can change the queue. Returns -1
 * if a signal stopped the wait. */
static int
mq_pause(void)
{
    struct timespec ts = { 0, MQ_POLL_NS };
    return nanosleep(&ts, NULL) < 0 && errno == EINTR ? -1 : 0;
}

/* Put a message on the queue. Wait while the queue is full. */
int
mq_send(mqd_t q, const char *msg, size_t len, unsigned prio)
{
    struct mq_head h;
    struct mq_slot s;
    long           i;

    for (;;) {
        if (mq_lock(q, F_WRLCK) < 0)
            return -1;
        if (mq_head(q, &h) < 0)
            goto fail;
        if ((long)len > h.msgsize) {
            errno = EMSGSIZE;
            goto fail;
        }
        if (h.curmsgs < h.maxmsg)
            break;
        mq_lock(q, F_UNLCK);
        if (q->flags & O_NONBLOCK) {
            errno = EAGAIN;
            return -1;
        }
        if (mq_pause() < 0)
            return -1;
    }
    for (i = 0; i < h.maxmsg; i++) {
        if (pread(q->fd, &s, sizeof(s), mq_slot_off(&h, i)) != (ssize_t)sizeof(s))
            goto fail;
        if (s.prio < 0)
            break;
    }
    s.prio = (long)prio;
    s.len = (long)len;
    s.seq = h.seq++;
    if (pwrite(q->fd, msg, len, mq_slot_off(&h, i) + (off_t)sizeof(s)) != (ssize_t)len
        || pwrite(q->fd, &s, sizeof(s), mq_slot_off(&h, i)) != (ssize_t)sizeof(s))
        goto fail;
    h.curmsgs++;
    pwrite(q->fd, &h, sizeof(h), 0);
    mq_lock(q, F_UNLCK);
    return 0;
fail:
    mq_lock(q, F_UNLCK);
    return -1;
}

/* Take the oldest message with the highest priority. Wait while the
 * queue is empty. */
ssize_t
mq_receive(mqd_t q, char *msg, size_t len, unsigned *prio)
{
    struct mq_head h;
    struct mq_slot s, best;
    long           i, bi = -1;
    ssize_t        n;

    for (;;) {
        if (mq_lock(q, F_WRLCK) < 0)
            return -1;
        if (mq_head(q, &h) < 0)
            goto fail;
        if ((long)len < h.msgsize) {
            errno = EMSGSIZE;
            goto fail;
        }
        if (h.curmsgs > 0)
            break;
        mq_lock(q, F_UNLCK);
        if (q->flags & O_NONBLOCK) {
            errno = EAGAIN;
            return -1;
        }
        if (mq_pause() < 0)
            return -1;
    }
    /* The oldest message that has the highest priority. */
    for (i = 0; i < h.maxmsg; i++) {
        if (pread(q->fd, &s, sizeof(s), mq_slot_off(&h, i)) != (ssize_t)sizeof(s))
            goto fail;
        if (s.prio < 0)
            continue;
        if (bi < 0 || s.prio > best.prio || (s.prio == best.prio && s.seq < best.seq)) {
            best = s;
            bi = i;
        }
    }
    if (bi < 0) {
        errno = EBADF;
        goto fail;
    }
    n = pread(q->fd, msg, (size_t)best.len, mq_slot_off(&h, bi) + (off_t)sizeof(best));
    if (n != best.len)
        goto fail;
    if (prio)
        *prio = (unsigned)best.prio;
    best.prio = -1;
    pwrite(q->fd, &best, sizeof(best), mq_slot_off(&h, bi));
    h.curmsgs--;
    pwrite(q->fd, &h, sizeof(h), 0);
    mq_lock(q, F_UNLCK);
    return n;
fail:
    mq_lock(q, F_UNLCK);
    return -1;
}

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
