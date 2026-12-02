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
 * System V IPC on FreeBSD, NetBSD and OpenBSD. The flag values and the
 * semctl commands are the same as picolibc's (the SVR4 values). The
 * IPC_RMID, IPC_SET and IPC_STAT commands are 0, 1 and 2 in the kernel.
 *
 * IPC_STAT and IPC_SET need the structures of FreeBSD 7, NetBSD 5 or
 * OpenBSD 5.5 and later. On older releases these two commands fail with
 * ENOSYS.
 */

#include "bsd-unix.h"
#include <stdarg.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>

/* The call numbers, and the release that has the structures below. */
#if defined(__FreeBSD__)
#define SYS_semop  222
#define SYS_shmget 231
#define SYS_msgctl (FB(700000) ? 511 : 224)
#define SYS_semctl (FB(700000) ? 510 : 220)
#define SYS_shmctl (FB(700000) ? 512 : 229)
#define IPC_NEW    FB(700000)
typedef long k_time_t;
#elif defined(__NetBSD__)
#define SYS_semop  222
#define SYS_shmget 231
#define SYS_msgctl (NB(5, 0) ? 444 : 224)
#define SYS_semctl (NB(5, 0) ? 442 : 220)
#define SYS_shmctl (NB(5, 0) ? 443 : 229)
#define IPC_NEW    NB(5, 0)
typedef int64_t k_time_t;
#else
#define SYS_semop  (__obsd_era >= 1 ? 290 : 222)
#define SYS_shmget (__obsd_era >= 1 ? 289 : 231)
#define SYS_msgctl (__obsd_era >= 1 ? 297 : 259)
#define SYS_semctl (__obsd_era >= 1 ? 295 : 257)
#define SYS_shmctl (__obsd_era >= 1 ? 296 : 258)
#define IPC_NEW    (__obsd_era >= 2)
typedef int64_t k_time_t;
#endif

/* The kernel struct ipc_perm. */
#if defined(__NetBSD__)
struct k_ipc_perm {
    uint32_t       uid, gid, cuid, cgid;
    uint32_t       mode;
    unsigned short seq;
    long           key;
};
#elif defined(__FreeBSD__)
struct k_ipc_perm {
    uint32_t       cuid, cgid, uid, gid;
    uint16_t       mode;
    unsigned short seq;
    long           key;
};
#else
struct k_ipc_perm {
    uint32_t       cuid, cgid, uid, gid;
    uint32_t       mode;
    unsigned short seq;
    long           key;
};
#endif

/* The kernel structures of the three kinds of IPC. */
#if defined(__NetBSD__)
struct k_msqid_ds {
    struct k_ipc_perm perm;
    unsigned long     qnum;
    size_t            qbytes;
    int32_t           lspid, lrpid;
    k_time_t          stime, rtime, ctime;
    void             *priv[3];
};
struct k_semid_ds {
    struct k_ipc_perm perm;
    unsigned short    nsems;
    k_time_t          otime, ctime;
    void             *priv;
};
struct k_shmid_ds {
    struct k_ipc_perm perm;
    size_t            segsz;
    int32_t           lpid, cpid;
    unsigned int      nattch;
    k_time_t          atime, dtime, ctime;
    void             *priv;
};
#elif defined(__FreeBSD__)
struct k_msqid_ds {
    struct k_ipc_perm perm;
    void             *first, *last;
    unsigned long     cbytes, qnum, qbytes;
    int32_t           lspid, lrpid;
    k_time_t          stime, rtime, ctime;
};
struct k_semid_ds {
    struct k_ipc_perm perm;
    void             *base;
    unsigned short    nsems;
    k_time_t          otime, ctime;
};
struct k_shmid_ds {
    struct k_ipc_perm perm;
    size_t            segsz;
    int32_t           lpid, cpid;
    unsigned int      nattch;
    k_time_t          atime, dtime, ctime;
};
#else
struct k_msqid_ds {
    struct k_ipc_perm perm;
    void             *first, *last;
    unsigned long     cbytes, qnum, qbytes;
    int32_t           lspid, lrpid;
    k_time_t          stime;
    long              pad1;
    k_time_t          rtime;
    long              pad2;
    k_time_t          ctime;
    long              pad3, pad4[4];
};
struct k_semid_ds {
    struct k_ipc_perm perm;
    void             *base;
    unsigned short    nsems;
    k_time_t          otime;
    long              pad1;
    k_time_t          ctime;
    long              pad2, pad3[4];
};
struct k_shmid_ds {
    struct k_ipc_perm perm;
    int               segsz;
    int32_t           lpid, cpid;
    short             nattch;
    k_time_t          atime;
    long              pad1;
    k_time_t          dtime;
    long              pad2;
    k_time_t          ctime;
    long              pad3;
    void             *priv;
};
#endif

/* Change an IPC control command to the kernel command, or return -1.
 * Set errno to ENOSYS if the command needs a structure that this release
 * does not have. */
static int
ipc_cmd(int cmd)
{
    switch (cmd) {
    case IPC_RMID:
        return 0;
    case IPC_SET:
    case IPC_STAT:
        if (!IPC_NEW) {
            errno = ENOSYS;
            return -1;
        }
        return cmd == IPC_SET ? 1 : 2;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Copy a kernel ipc_perm to picolibc's. */
static void
perm_from_kernel(struct ipc_perm *p, const struct k_ipc_perm *k)
{
    p->uid = k->uid;
    p->gid = k->gid;
    p->cuid = k->cuid;
    p->cgid = k->cgid;
    p->mode = k->mode;
    p->seq = k->seq;
    p->key = (key_t)k->key;
}

/* Copy the parts of picolibc's ipc_perm that IPC_SET changes. */
static void
perm_to_kernel(struct k_ipc_perm *k, const struct ipc_perm *p)
{
    k->uid = p->uid;
    k->gid = p->gid;
    k->mode = p->mode;
}

/* Get the ID of a message queue. */
int
msgget(key_t key, int flag)
{
    return (int)bsd_call2(225, key, flag);
}

/* Do a control command on a message queue. */
int
msgctl(int id, int cmd, struct msqid_ds *buf)
{
    struct k_msqid_ds k;
    int               kcmd = ipc_cmd(cmd);
    if (kcmd < 0)
        return -1;
    if (kcmd == 0)
        return (int)bsd_call3(SYS_msgctl, id, 0, NULL);
    memset(&k, 0, sizeof(k));
    if (bsd_call3(SYS_msgctl, id, 2, &k) < 0)
        return -1;
    if (kcmd == 1) {
        perm_to_kernel(&k.perm, &buf->msg_perm);
        k.qbytes = buf->msg_qbytes;
        return (int)bsd_call3(SYS_msgctl, id, 1, &k);
    }
    memset(buf, 0, sizeof(*buf));
    perm_from_kernel(&buf->msg_perm, &k.perm);
    buf->msg_qnum = k.qnum;
    buf->msg_qbytes = k.qbytes;
    buf->msg_lspid = k.lspid;
    buf->msg_lrpid = k.lrpid;
    buf->msg_stime = (time_t)k.stime;
    buf->msg_rtime = (time_t)k.rtime;
    buf->msg_ctime = (time_t)k.ctime;
    return 0;
}

/* Receive a message. */
ssize_t
msgrcv(int id, void *msg, size_t size, long type, int flag)
{
    return (ssize_t)bsd_call5(227, id, msg, size, type, flag);
}

/* Send a message. */
int
msgsnd(int id, const void *msg, size_t size, int flag)
{
    return (int)bsd_call4(226, id, msg, size, flag);
}

/* Get the ID of a semaphore set. */
int
semget(key_t key, int n, int flag)
{
    return (int)bsd_call3(221, key, n, flag);
}

/* Do operations on a semaphore set. struct sembuf has the kernel's
 * layout. */
int
semop(int id, struct sembuf *ops, size_t n)
{
    return (int)bsd_call3(SYS_semop, id, ops, n);
}

/* The fourth argument of semctl. The kernel takes a pointer to it. */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* The kernel form of the fourth argument. */
union k_semun {
    int                val;
    struct k_semid_ds *buf;
    unsigned short    *array;
};

/* Do a control command on a semaphore set. */
int
semctl(int id, int num, int cmd, ...)
{
    struct k_semid_ds k;
    union semun       arg;
    union k_semun     karg;
    va_list           ap;
    int               kcmd;

    va_start(ap, cmd);
    arg = va_arg(ap, union semun);
    va_end(ap);
    memset(&karg, 0, sizeof(karg));

    switch (cmd) {
    case IPC_RMID:
    case IPC_SET:
    case IPC_STAT:
        kcmd = ipc_cmd(cmd);
        if (kcmd < 0)
            return -1;
        if (kcmd == 0)
            return (int)bsd_call4(SYS_semctl, id, num, 0, &karg);
        memset(&k, 0, sizeof(k));
        karg.buf = &k;
        if (bsd_call4(SYS_semctl, id, num, 2, &karg) < 0)
            return -1;
        if (kcmd == 1) {
            perm_to_kernel(&k.perm, &arg.buf->sem_perm);
            return (int)bsd_call4(SYS_semctl, id, num, 1, &karg);
        }
        memset(arg.buf, 0, sizeof(*arg.buf));
        perm_from_kernel(&arg.buf->sem_perm, &k.perm);
        arg.buf->sem_nsems = k.nsems;
        arg.buf->sem_otime = (time_t)k.otime;
        arg.buf->sem_ctime = (time_t)k.ctime;
        return 0;
    case SETVAL:
        karg.val = arg.val;
        break;
    case GETALL:
    case SETALL:
        karg.array = arg.array;
        break;
    default:
        break;
    }
    return (int)bsd_call4(SYS_semctl, id, num, cmd, &karg);
}

/* Attach a shared memory segment. */
void *
shmat(int id, const void *addr, int flag)
{
    long r = bsd_call3(228, id, addr, flag);
    return r == -1 ? (void *)-1 : (void *)(intptr_t)r;
}

/* Detach a shared memory segment. */
int
shmdt(const void *addr)
{
    return (int)bsd_call1(230, addr);
}

/* Get the ID of a shared memory segment. */
int
shmget(key_t key, size_t size, int flag)
{
    return (int)bsd_call3(SYS_shmget, key, size, flag);
}

/* Do a control command on a shared memory segment. */
int
shmctl(int id, int cmd, struct shmid_ds *buf)
{
    struct k_shmid_ds k;
    int               kcmd = ipc_cmd(cmd);
    if (kcmd < 0)
        return -1;
    if (kcmd == 0)
        return (int)bsd_call3(SYS_shmctl, id, 0, NULL);
    memset(&k, 0, sizeof(k));
    if (bsd_call3(SYS_shmctl, id, 2, &k) < 0)
        return -1;
    if (kcmd == 1) {
        perm_to_kernel(&k.perm, &buf->shm_perm);
        return (int)bsd_call3(SYS_shmctl, id, 1, &k);
    }
    memset(buf, 0, sizeof(*buf));
    perm_from_kernel(&buf->shm_perm, &k.perm);
    buf->shm_segsz = (size_t)k.segsz;
    buf->shm_lpid = k.lpid;
    buf->shm_cpid = k.cpid;
    buf->shm_nattch = (shmatt_t)k.nattch;
    buf->shm_atime = (time_t)k.atime;
    buf->shm_dtime = (time_t)k.dtime;
    buf->shm_ctime = (time_t)k.ctime;
    return 0;
}
