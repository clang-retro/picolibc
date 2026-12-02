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
#include <fcntl.h>
#include <limits.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * Semaphores. An unnamed semaphore keeps its count and its wait queue in
 * the sem_t: it is for the threads of one process. A named semaphore is
 * a file in /tmp with the count in its first 4 bytes. A record lock
 * (fcntl F_SETLKW) on the count makes each change atomic between
 * processes. A process that waits for a named semaphore checks the count
 * again after a short sleep.
 */

#define SEM_POLL_NS 10000000L /* 10 ms */

/* Set up an unnamed semaphore with the start value. */
int
sem_init(sem_t *sem, int pshared, unsigned value)
{
    if (value > SEM_VALUE_MAX) {
        errno = EINVAL;
        return -1;
    }
    if (pshared) {
        /* The waiters of a process-shared semaphore would be in other
         * processes, which this library cannot wake. */
        errno = ENOSYS;
        return -1;
    }
    sem->__count = (int)value;
    sem->__fd = -1;
    sem->__waiters = NULL;
    return 0;
}

/* Remove an unnamed semaphore. No thread can wait on it. */
int
sem_destroy(sem_t *sem)
{
    if (sem->__fd >= 0 || sem->__waiters) {
        errno = sem->__fd >= 0 ? EINVAL : EBUSY;
        return -1;
    }
    return 0;
}

/* Lock (type F_WRLCK) or unlock (F_UNLCK) the count of a named
 * semaphore. */
static int
sem_lock(sem_t *sem, short type)
{
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_type = type;
    fl.l_whence = SEEK_SET;
    fl.l_start = 0;
    fl.l_len = sizeof(int);
    while (fcntl(sem->__fd, F_SETLKW, &fl) < 0)
        if (errno != EINTR)
            return -1;
    return 0;
}

/* Read or write the count of a named semaphore. Call with the lock. */
static int
sem_count(sem_t *sem, int *count, int write)
{
    ssize_t n = write ? pwrite(sem->__fd, count, sizeof(*count), 0)
                      : pread(sem->__fd, count, sizeof(*count), 0);
    if (n == 0 && !write) {
        /* The process that makes the file did not write the count yet. */
        *count = 0;
        return 0;
    }
    if (n != (ssize_t)sizeof(*count)) {
        if (n >= 0)
            errno = EIO;
        return -1;
    }
    return 0;
}

/*
 * Add delta to the count of a named semaphore, if the result is not
 * negative. Returns 1 if it changed the count, 0 if the count is too
 * small, -1 on error. If value is not NULL, it gets the count.
 */
static int
sem_named_change(sem_t *sem, int delta, int *value)
{
    int count, r = 0;
    if (sem_lock(sem, F_WRLCK) < 0)
        return -1;
    if (sem_count(sem, &count, 0) < 0) {
        r = -1;
    } else if (count + delta >= 0) {
        if (delta > 0 && count > SEM_VALUE_MAX - delta) {
            errno = EOVERFLOW;
            r = -1;
        } else {
            count += delta;
            r = delta ? (sem_count(sem, &count, 1) < 0 ? -1 : 1) : 1;
        }
    }
    if (value)
        *value = count;
    sem_lock(sem, F_UNLCK);
    return r;
}

/* Wait on sem until abstime (if it is not NULL). */
static int
sem_wait_until(sem_t *sem, const struct timespec *abstime)
{
    if (sem->__fd >= 0) {
        for (;;) {
            struct timespec now, poll = { 0, SEM_POLL_NS };
            int             r = sem_named_change(sem, -1, NULL);
            if (r != 0)
                return r < 0 ? -1 : 0;
            if (abstime) {
                __unix_now(&now);
                if (__unix_timecmp(&now, abstime) >= 0) {
                    errno = ETIMEDOUT;
                    return -1;
                }
            }
            if (nanosleep(&poll, NULL) < 0 && errno == EINTR)
                return -1;
        }
    }
    while (sem->__count <= 0) {
        if (__pt_block_queue(&sem->__waiters, abstime) == ETIMEDOUT && sem->__count <= 0) {
            errno = ETIMEDOUT;
            return -1;
        }
        __pt_testcancel();
    }
    sem->__count--;
    return 0;
}

/* Decrease the semaphore. Wait while the value is zero. */
int
sem_wait(sem_t *sem)
{
    __pt_testcancel();
    return sem_wait_until(sem, NULL);
}

/* Decrease the semaphore. Wait while the value is zero, but not after
 * abstime. */
int
sem_timedwait(sem_t *sem, const struct timespec *abstime)
{
    if (abstime->tv_nsec < 0 || abstime->tv_nsec >= 1000000000L) {
        errno = EINVAL;
        return -1;
    }
    __pt_testcancel();
    return sem_wait_until(sem, abstime);
}

/* Decrease the semaphore if the value is more than zero. Do not wait. */
int
sem_trywait(sem_t *sem)
{
    if (sem->__fd >= 0) {
        int r = sem_named_change(sem, -1, NULL);
        if (r == 0)
            errno = EAGAIN;
        return r > 0 ? 0 : -1;
    }
    if (sem->__count <= 0) {
        errno = EAGAIN;
        return -1;
    }
    sem->__count--;
    return 0;
}

/* Increase the semaphore and wake one waiting thread. */
int
sem_post(sem_t *sem)
{
    if (sem->__fd >= 0)
        return sem_named_change(sem, 1, NULL) > 0 ? 0 : -1;
    if (sem->__count >= SEM_VALUE_MAX) {
        errno = EOVERFLOW;
        return -1;
    }
    sem->__count++;
    __pt_wake_first(&sem->__waiters);
    return 0;
}

/* Get the value of the semaphore. */
int
sem_getvalue(sem_t *sem, int *value)
{
    if (sem->__fd >= 0)
        return sem_named_change(sem, 0, value) < 0 ? -1 : 0;
    *value = sem->__count;
    return 0;
}

/* Make the file name of a named object: /tmp/.<kind>.<name>, with the
 * slashes of name changed to underscores. */
int
__unix_ipc_path(const char *kind, const char *name, char *buf, size_t size)
{
    size_t n;
    char  *p;

    if (!name || !*name) {
        errno = EINVAL;
        return -1;
    }
    while (*name == '/')
        name++;
    n = strlen("/tmp/.") + strlen(kind) + 1 + strlen(name) + 1;
    if (n > size || strlen(name) > NAME_MAX - 8) {
        errno = ENAMETOOLONG;
        return -1;
    }
    strcpy(buf, "/tmp/.");
    strcat(buf, kind);
    strcat(buf, ".");
    p = buf + strlen(buf);
    strcpy(p, name);
    for (; *p; p++)
        if (*p == '/')
            *p = '_';
    return 0;
}

/* Open or make a named semaphore. */
sem_t *
sem_open(const char *name, int oflag, ...)
{
    char   path[PATH_MAX];
    mode_t mode = 0;
    int    value = 0, fd, count, created;
    sem_t *sem;

    if (oflag & O_CREAT) {
        va_list ap;
        va_start(ap, oflag);
        mode = (mode_t)va_arg(ap, int);
        value = (int)va_arg(ap, unsigned);
        va_end(ap);
        if (value < 0 || value > SEM_VALUE_MAX) {
            errno = EINVAL;
            return SEM_FAILED;
        }
    }
    if (__unix_ipc_path("sem", name, path, sizeof(path)) < 0)
        return SEM_FAILED;
    sem = malloc(sizeof(*sem));
    if (!sem) {
        errno = ENOSPC;
        return SEM_FAILED;
    }
    created = 0;
    if ((oflag & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL)) {
        fd = open(path, O_RDWR | O_CREAT | O_EXCL, mode);
        created = fd >= 0;
    } else {
        fd = open(path, O_RDWR);
        if (fd < 0 && errno == ENOENT && (oflag & O_CREAT)) {
            fd = open(path, O_RDWR | O_CREAT | O_EXCL, mode);
            created = fd >= 0;
            if (fd < 0 && errno == EEXIST)
                fd = open(path, O_RDWR);
        }
    }
    if (created) {
        /* Write the start value under the lock. */
        sem->__fd = fd;
        sem_lock(sem, F_WRLCK);
        count = value;
        sem_count(sem, &count, 1);
        sem_lock(sem, F_UNLCK);
    }
    if (fd < 0) {
        free(sem);
        return SEM_FAILED;
    }
    sem->__fd = fd;
    sem->__count = 0;
    sem->__waiters = NULL;
    return sem;
}

/* Close a named semaphore. */
int
sem_close(sem_t *sem)
{
    if (sem->__fd < 0) {
        errno = EINVAL;
        return -1;
    }
    close(sem->__fd);
    free(sem);
    return 0;
}

/* Remove the name of a named semaphore. */
int
sem_unlink(const char *name)
{
    char path[PATH_MAX];
    if (__unix_ipc_path("sem", name, path, sizeof(path)) < 0)
        return -1;
    return unlink(path);
}
