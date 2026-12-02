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
#include <stdarg.h>
#include <string.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>

/*
 * System V IPC on IRIX and Solaris, with the msgsys, semsys and shmsys
 * calls. The flag and command values of <sys/ipc.h> are the kernel
 * values. The structures have the SVR4 layout: long and pointer fields
 * are the size of a long in the ABI.
 */

/* The kernel struct ipc_perm. */
struct k_ipc_perm {
    uint32_t      uid, gid, cuid, cgid;
    uint32_t      mode;
    unsigned long seq;
    int32_t       key;
    long          pad[4];
};

struct k_msqid_ds {
    struct k_ipc_perm perm;
    void             *first, *last;
    unsigned long     cbytes, qnum, qbytes;
    int32_t           lspid, lrpid;
    long              stime, pad1, rtime, pad2, ctime, pad3;
    long              pad4[4];
};

struct k_semid_ds {
    struct k_ipc_perm perm;
    void             *base;
    unsigned short    nsems;
    long              otime, pad1, ctime, pad2;
    long              pad3[4];
};

struct k_shmid_ds {
    struct k_ipc_perm perm;
    unsigned long     segsz;
    void             *amp;
    unsigned short    lkcnt;
    int32_t           lpid, cpid;
    unsigned long     nattch, cnattch;
    long              atime, pad1, dtime, pad2, ctime, pad3;
    long              pad4[4];
};

/* Copy a kernel ipc_perm to picolibc's. */
static void
perm_from_kernel(struct ipc_perm *p, const struct k_ipc_perm *k)
{
    p->uid = k->uid;
    p->gid = k->gid;
    p->cuid = k->cuid;
    p->cgid = k->cgid;
    p->mode = k->mode;
    p->seq = (unsigned short)k->seq;
    p->key = k->key;
}

/* Copy the parts of picolibc's ipc_perm that IPC_SET changes. */
static void
perm_to_kernel(struct k_ipc_perm *k, const struct ipc_perm *p)
{
    k->uid = p->uid;
    k->gid = p->gid;
    k->mode = p->mode;
}

#define MSG_GET 0
#define MSG_CTL 1
#define MSG_RCV 2
#define MSG_SND 3

/* Get the ID of a message queue. */
int
msgget(key_t key, int flag)
{
    return (int)svr4_call3(SYS_msgsys, MSG_GET, key, flag);
}

/* Do a control command on a message queue. */
int
msgctl(int id, int cmd, struct msqid_ds *buf)
{
    struct k_msqid_ds k;
    memset(&k, 0, sizeof(k));
    if (cmd == IPC_SET) {
        if (svr4_call4(SYS_msgsys, MSG_CTL, id, IPC_STAT, &k) < 0)
            return -1;
        perm_to_kernel(&k.perm, &buf->msg_perm);
        k.qbytes = buf->msg_qbytes;
    }
    if (svr4_call4(SYS_msgsys, MSG_CTL, id, cmd, &k) < 0)
        return -1;
    if (cmd == IPC_STAT) {
        memset(buf, 0, sizeof(*buf));
        perm_from_kernel(&buf->msg_perm, &k.perm);
        buf->msg_qnum = k.qnum;
        buf->msg_qbytes = k.qbytes;
        buf->msg_lspid = k.lspid;
        buf->msg_lrpid = k.lrpid;
        buf->msg_stime = k.stime;
        buf->msg_rtime = k.rtime;
        buf->msg_ctime = k.ctime;
    }
    return 0;
}

/* Receive a message. */
ssize_t
msgrcv(int id, void *msg, size_t size, long type, int flag)
{
    return (ssize_t)svr4_call6(SYS_msgsys, MSG_RCV, id, msg, size, type, flag);
}

/* Send a message. */
int
msgsnd(int id, const void *msg, size_t size, int flag)
{
    return (int)svr4_call5(SYS_msgsys, MSG_SND, id, msg, size, flag);
}

#define SEM_CTL 0
#define SEM_GET 1
#define SEM_OP  2

/* Get the ID of a semaphore set. */
int
semget(key_t key, int n, int flag)
{
    return (int)svr4_call4(SYS_semsys, SEM_GET, key, n, flag);
}

/* Do operations on a semaphore set. */
int
semop(int id, struct sembuf *ops, size_t n)
{
    return (int)svr4_call4(SYS_semsys, SEM_OP, id, ops, n);
}

/* The fourth argument of semctl. */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* Do a control command on a semaphore set. */
int
semctl(int id, int num, int cmd, ...)
{
    struct k_semid_ds k;
    union semun       arg;
    va_list           ap;

    va_start(ap, cmd);
    arg = va_arg(ap, union semun);
    va_end(ap);
    switch (cmd) {
    case IPC_STAT:
    case IPC_SET:
        memset(&k, 0, sizeof(k));
        if (svr4_call5(SYS_semsys, SEM_CTL, id, num, IPC_STAT, &k) < 0)
            return -1;
        if (cmd == IPC_SET) {
            perm_to_kernel(&k.perm, &arg.buf->sem_perm);
            return (int)svr4_call5(SYS_semsys, SEM_CTL, id, num, IPC_SET, &k);
        }
        memset(arg.buf, 0, sizeof(*arg.buf));
        perm_from_kernel(&arg.buf->sem_perm, &k.perm);
        arg.buf->sem_nsems = k.nsems;
        arg.buf->sem_otime = k.otime;
        arg.buf->sem_ctime = k.ctime;
        return 0;
    case SETVAL:
        return (int)svr4_call5(SYS_semsys, SEM_CTL, id, num, cmd, arg.val);
    case GETALL:
    case SETALL:
        return (int)svr4_call5(SYS_semsys, SEM_CTL, id, num, cmd, arg.array);
    default:
        return (int)svr4_call5(SYS_semsys, SEM_CTL, id, num, cmd, 0);
    }
}

#define SHM_AT  0
#define SHM_CTL 1
#define SHM_DT  2
#define SHM_GET 3

/* Attach a shared memory segment. */
void *
shmat(int id, const void *addr, int flag)
{
    long r = svr4_call4(SYS_shmsys, SHM_AT, id, addr, flag);
    return r == -1 ? (void *)-1 : (void *)(intptr_t)r;
}

/* Detach a shared memory segment. */
int
shmdt(const void *addr)
{
    return (int)svr4_call2(SYS_shmsys, SHM_DT, addr);
}

/* Get the ID of a shared memory segment. */
int
shmget(key_t key, size_t size, int flag)
{
    return (int)svr4_call4(SYS_shmsys, SHM_GET, key, size, flag);
}

/* Do a control command on a shared memory segment. */
int
shmctl(int id, int cmd, struct shmid_ds *buf)
{
    struct k_shmid_ds k;
    memset(&k, 0, sizeof(k));
    if (cmd == IPC_SET) {
        if (svr4_call4(SYS_shmsys, SHM_CTL, id, IPC_STAT, &k) < 0)
            return -1;
        perm_to_kernel(&k.perm, &buf->shm_perm);
    }
    if (svr4_call4(SYS_shmsys, SHM_CTL, id, cmd, &k) < 0)
        return -1;
    if (cmd == IPC_STAT) {
        memset(buf, 0, sizeof(*buf));
        perm_from_kernel(&buf->shm_perm, &k.perm);
        buf->shm_segsz = k.segsz;
        buf->shm_lpid = k.lpid;
        buf->shm_cpid = k.cpid;
        buf->shm_nattch = k.nattch;
        buf->shm_atime = k.atime;
        buf->shm_dtime = k.dtime;
        buf->shm_ctime = k.ctime;
    }
    return 0;
}
