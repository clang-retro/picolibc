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
 * The IPC calls of DOS: System V message queues, semaphore sets and
 * shared memory, POSIX semaphores and POSIX message queues. DOS runs one
 * process, so all the objects are in the memory of the program. They
 * connect the threads of the program (32-bit DOS) and the signal
 * handlers with the main program. A call that must wait gives the time
 * to the other threads, and stops with EINTR after a signal handler.
 */

#include "local-msdos.h"
#include <fcntl.h>
#include <limits.h>
#include <mqueue.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef __DPMI__
#include <pthread.h>
#endif

/*
 * Waiting.
 */

/* Give the time to other work once. Returns -1 with EINTR if a signal
 * handler ran since the wait started (sigs is the count then). */
static int
ipc_wait(unsigned sigs)
{
    /* Function 0Bh lets DOS see Ctrl-C and delivers the signals. */
    struct __msdos_regs r = { .ax = 0x0b00 };
    __msdos_int21(&r);
#ifdef __DPMI__
    /* Let the other threads run. */
    sched_yield();
#else
    /* INT 2Fh function 1680h gives the time slice to Windows or DOSBox. */
    __asm__ volatile("int $0x2f" : : "a"(0x1680) : "memory", "cc");
#endif
    if (sigs != __msdos_sig_count) {
        errno = EINTR;
        return -1;
    }
    return 0;
}

/* Tells if the time abstime (CLOCK_REALTIME) has passed. */
static int
ipc_passed(const struct timespec *abstime)
{
    struct timespec now;
    if (!abstime)
        return 0;
    clock_gettime(CLOCK_REALTIME, &now);
    return now.tv_sec > abstime->tv_sec
        || (now.tv_sec == abstime->tv_sec && now.tv_nsec >= abstime->tv_nsec);
}

/*
 * ftok.
 */

/* Make an IPC key from the full path of path and id. DOS files have no
 * inode numbers, so the key is a hash of the full path. */
key_t
ftok(const char *path, int id)
{
    char          full[PATH_MAX];
    struct stat   st;
    unsigned long h = 5381;
    const char   *p;
    if (stat(path, &st) < 0)
        return (key_t)-1;
    if (!realpath(path, full))
        return (key_t)-1;
    for (p = full; *p; p++) {
        char c = *p;
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        if (c == '/')
            c = '\\';
        h = h * 33 + (unsigned char)c;
    }
    return (key_t)(((unsigned long)(id & 0xff) << 24) | (h & 0xffffffUL));
}

/*
 * The System V objects. Each kind has a table of IPC_MAX entries. The ID
 * of an entry is its index plus IPC_MAX times its sequence number, so an
 * old ID does not name a new entry.
 */

#define IPC_MAX 32

/* The parts that all System V objects have. */
struct ipc_obj {
    struct ipc_perm perm;
    time_t          ctime;
};

/* A table of one kind of object. */
struct ipc_table {
    struct ipc_obj *slot[IPC_MAX];
    unsigned short  seq[IPC_MAX];
};

/* Find the object of id in t, or set errno to EINVAL. */
static struct ipc_obj *
ipc_find(struct ipc_table *t, int id)
{
    int i = id % IPC_MAX;
    if (id < 0 || !t->slot[i] || t->slot[i]->perm.seq != (unsigned short)(id / IPC_MAX)) {
        errno = EINVAL;
        return NULL;
    }
    return t->slot[i];
}

/* The ID of slot i. */
static int
ipc_id(struct ipc_table *t, int i)
{
    return (int)t->seq[i] * IPC_MAX + i;
}

/* The get call of each kind: find the object of key, or make one of size
 * bytes. Returns the slot, or -1. init fills a new object and returns 0,
 * or -1. check tests an object that exists, and returns 0 or -1. */
static int
ipc_get(struct ipc_table *t, key_t key, int flag, size_t size,
        int (*init)(struct ipc_obj *, void *), int (*check)(struct ipc_obj *, void *), void *arg)
{
    int i, free_slot = -1;
    for (i = 0; i < IPC_MAX; i++) {
        if (!t->slot[i]) {
            if (free_slot < 0)
                free_slot = i;
            continue;
        }
        if (key != IPC_PRIVATE && t->slot[i]->perm.key == key) {
            if ((flag & IPC_CREAT) && (flag & IPC_EXCL)) {
                errno = EEXIST;
                return -1;
            }
            if (check && check(t->slot[i], arg) < 0)
                return -1;
            return ipc_id(t, i);
        }
    }
    if (key != IPC_PRIVATE && !(flag & IPC_CREAT)) {
        errno = ENOENT;
        return -1;
    }
    if (free_slot < 0) {
        errno = ENOSPC;
        return -1;
    }
    struct ipc_obj *o = calloc(1, size);
    if (!o)
        return -1;
    o->perm.key = key;
    o->perm.mode = (mode_t)(flag & 0777);
    o->perm.seq = t->seq[free_slot];
    o->ctime = time(NULL);
    if (init && init(o, arg) < 0) {
        free(o);
        return -1;
    }
    t->slot[free_slot] = o;
    return ipc_id(t, free_slot);
}

/* Remove the object of id from t. */
static void
ipc_remove(struct ipc_table *t, int id)
{
    int i = id % IPC_MAX;
    t->slot[i] = NULL;
    t->seq[i]++;
}

/* The IPC_SET part of the ctl calls: the owner and the mode. */
static void
ipc_set(struct ipc_obj *o, const struct ipc_perm *p)
{
    o->perm.uid = p->uid;
    o->perm.gid = p->gid;
    o->perm.mode = p->mode & 0777;
    o->ctime = time(NULL);
}

/*
 * Message queues.
 */

#define MSG_QBYTES 16384

/* One message: the type, the length and the text. */
struct msg {
    struct msg *next;
    long        type;
    size_t      len;
    char        text[];
};

struct msq {
    struct ipc_obj obj;
    struct msg    *head, **tail;
    msgqnum_t      qnum;
    msglen_t       qbytes, cbytes;
    pid_t          lspid, lrpid;
    time_t         stime, rtime;
};

static struct ipc_table msq_table;

/* Fill a new message queue. */
static int
msq_init(struct ipc_obj *o, void *arg)
{
    struct msq *q = (struct msq *)o;
    (void)arg;
    q->tail = &q->head;
    q->qbytes = MSG_QBYTES;
    return 0;
}

/* Get the message queue of key, or make one. */
int
msgget(key_t key, int flag)
{
    return ipc_get(&msq_table, key, flag, sizeof(struct msq), msq_init, NULL, NULL);
}

/* Get, set or remove a message queue. */
int
msgctl(int id, int cmd, struct msqid_ds *buf)
{
    struct msq *q = (struct msq *)ipc_find(&msq_table, id);
    if (!q)
        return -1;
    switch (cmd) {
    case IPC_STAT:
        memset(buf, 0, sizeof(*buf));
        buf->msg_perm = q->obj.perm;
        buf->msg_qnum = q->qnum;
        buf->msg_qbytes = q->qbytes;
        buf->msg_lspid = q->lspid;
        buf->msg_lrpid = q->lrpid;
        buf->msg_stime = q->stime;
        buf->msg_rtime = q->rtime;
        buf->msg_ctime = q->obj.ctime;
        return 0;
    case IPC_SET:
        ipc_set(&q->obj, &buf->msg_perm);
        q->qbytes = buf->msg_qbytes;
        return 0;
    case IPC_RMID:
        while (q->head) {
            struct msg *m = q->head;
            q->head = m->next;
            free(m);
        }
        ipc_remove(&msq_table, id);
        free(q);
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Put a message on a queue. msg is a long type and size bytes of text. */
int
msgsnd(int id, const void *msg, size_t size, int flag)
{
    unsigned    sigs = __msdos_sig_count;
    long        type;
    struct msq *q;
    memcpy(&type, msg, sizeof(type));
    if (type <= 0) {
        errno = EINVAL;
        return -1;
    }
    for (;;) {
        q = (struct msq *)ipc_find(&msq_table, id);
        if (!q) {
            errno = EIDRM;
            return -1;
        }
        if (size > q->qbytes) {
            errno = EINVAL;
            return -1;
        }
        if (q->cbytes + size <= q->qbytes)
            break;
        if (flag & IPC_NOWAIT) {
            errno = EAGAIN;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    struct msg *m = malloc(sizeof(*m) + size);
    if (!m) {
        errno = ENOMEM;
        return -1;
    }
    m->next = NULL;
    m->type = type;
    m->len = size;
    memcpy(m->text, (const char *)msg + sizeof(long), size);
    *q->tail = m;
    q->tail = &m->next;
    q->qnum++;
    q->cbytes += size;
    q->lspid = getpid();
    q->stime = time(NULL);
    return 0;
}

/* Find the message that msgrcv takes: the first one (type 0), the first
 * of the type (type > 0), or the first of the lowest type up to -type. */
static struct msg **
msq_pick(struct msq *q, long type)
{
    struct msg **p, **best = NULL;
    for (p = &q->head; *p; p = &(*p)->next) {
        if (type == 0 || (type > 0 && (*p)->type == type))
            return p;
        if (type < 0 && (*p)->type <= -type && (!best || (*p)->type < (*best)->type))
            best = p;
    }
    return best;
}

/* Take a message from a queue. */
ssize_t
msgrcv(int id, void *msg, size_t size, long type, int flag)
{
    unsigned     sigs = __msdos_sig_count;
    struct msq  *q;
    struct msg **p, *m;
    for (;;) {
        q = (struct msq *)ipc_find(&msq_table, id);
        if (!q) {
            errno = EIDRM;
            return -1;
        }
        p = msq_pick(q, type);
        if (p)
            break;
        if (flag & IPC_NOWAIT) {
            errno = ENOMSG;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    m = *p;
    if (m->len > size && !(flag & MSG_NOERROR)) {
        errno = E2BIG;
        return -1;
    }
    if (m->len < size)
        size = m->len;
    *p = m->next;
    if (q->tail == &m->next)
        q->tail = p;
    memcpy(msg, &m->type, sizeof(long));
    memcpy((char *)msg + sizeof(long), m->text, size);
    q->qnum--;
    q->cbytes -= m->len;
    q->lrpid = getpid();
    q->rtime = time(NULL);
    free(m);
    return (ssize_t)size;
}

/*
 * Semaphore sets.
 */

struct sem_one {
    unsigned short val;
    pid_t          pid;
};

struct semset {
    struct ipc_obj obj;
    unsigned short nsems;
    time_t         otime;
    struct sem_one sem[];
};

static struct ipc_table sem_table;

/* Fill a new semaphore set. */
static int
semset_init(struct ipc_obj *o, void *arg)
{
    struct semset *s = (struct semset *)o;
    s->nsems = (unsigned short)*(int *)arg;
    return 0;
}

/* Check the size of a set that exists. */
static int
semset_check(struct ipc_obj *o, void *arg)
{
    if (*(int *)arg > (int)((struct semset *)o)->nsems) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Get the semaphore set of key, or make one of n semaphores. */
int
semget(key_t key, int n, int flag)
{
    if (n < 0 || n > SHRT_MAX) {
        errno = EINVAL;
        return -1;
    }
    return ipc_get(&sem_table, key, flag,
                   sizeof(struct semset) + (size_t)n * sizeof(struct sem_one), semset_init,
                   semset_check, &n);
}

/* Tells if the operations can all be done now. */
static int
semop_ready(struct semset *s, const struct sembuf *ops, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++) {
        int v = s->sem[ops[i].sem_num].val;
        if (ops[i].sem_op < 0 && v < -ops[i].sem_op)
            return 0;
        if (ops[i].sem_op == 0 && v != 0)
            return 0;
    }
    return 1;
}

/* Do the operations on a semaphore set, all at once. */
int
semop(int id, struct sembuf *ops, size_t n)
{
    unsigned       sigs = __msdos_sig_count;
    struct semset *s;
    size_t         i;
    int            nowait = 0;
    for (;;) {
        s = (struct semset *)ipc_find(&sem_table, id);
        if (!s) {
            errno = EIDRM;
            return -1;
        }
        for (i = 0; i < n; i++) {
            if (ops[i].sem_num >= s->nsems) {
                errno = EFBIG;
                return -1;
            }
            if (ops[i].sem_flg & IPC_NOWAIT)
                nowait = 1;
        }
        if (semop_ready(s, ops, n))
            break;
        if (nowait) {
            errno = EAGAIN;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    for (i = 0; i < n; i++) {
        int v = s->sem[ops[i].sem_num].val + ops[i].sem_op;
        if (v > SHRT_MAX) {
            errno = ERANGE;
            return -1;
        }
    }
    for (i = 0; i < n; i++) {
        s->sem[ops[i].sem_num].val = (unsigned short)(s->sem[ops[i].sem_num].val + ops[i].sem_op);
        s->sem[ops[i].sem_num].pid = getpid();
    }
    s->otime = time(NULL);
    return 0;
}

/* The fourth argument of semctl. */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* Control a semaphore set. */
int
semctl(int id, int num, int cmd, ...)
{
    struct semset *s = (struct semset *)ipc_find(&sem_table, id);
    union semun    arg;
    va_list        ap;
    int            i;
    if (!s)
        return -1;
    /* The argument is a union semun. Read the member that cmd uses: a
     * union in a variable argument list is not passed the same way by
     * all compilers of 16-bit code. */
    va_start(ap, cmd);
    arg.val = 0;
    if (cmd == SETVAL)
        arg.val = va_arg(ap, int);
    else if (cmd == IPC_STAT || cmd == IPC_SET)
        arg.buf = va_arg(ap, struct semid_ds *);
    else if (cmd == GETALL || cmd == SETALL)
        arg.array = va_arg(ap, unsigned short *);
    va_end(ap);
    if ((cmd == GETVAL || cmd == SETVAL || cmd == GETPID || cmd == GETNCNT || cmd == GETZCNT)
        && (num < 0 || num >= (int)s->nsems)) {
        errno = EINVAL;
        return -1;
    }
    switch (cmd) {
    case GETVAL:
        return s->sem[num].val;
    case SETVAL:
        if (arg.val < 0 || arg.val > SHRT_MAX) {
            errno = ERANGE;
            return -1;
        }
        s->sem[num].val = (unsigned short)arg.val;
        s->obj.ctime = time(NULL);
        return 0;
    case GETPID:
        return s->sem[num].pid;
    case GETNCNT:
    case GETZCNT:
        /* The waiters are threads of this program, which are not
         * counted. */
        return 0;
    case GETALL:
        for (i = 0; i < (int)s->nsems; i++)
            arg.array[i] = s->sem[i].val;
        return 0;
    case SETALL:
        for (i = 0; i < (int)s->nsems; i++)
            s->sem[i].val = arg.array[i];
        s->obj.ctime = time(NULL);
        return 0;
    case IPC_STAT:
        memset(arg.buf, 0, sizeof(*arg.buf));
        arg.buf->sem_perm = s->obj.perm;
        arg.buf->sem_nsems = s->nsems;
        arg.buf->sem_otime = s->otime;
        arg.buf->sem_ctime = s->obj.ctime;
        return 0;
    case IPC_SET:
        ipc_set(&s->obj, &arg.buf->sem_perm);
        return 0;
    case IPC_RMID:
        ipc_remove(&sem_table, id);
        free(s);
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}

/*
 * Shared memory. A segment is a block of zeroed memory; each attach gives
 * the same address.
 */

struct shmseg {
    struct ipc_obj obj;
    size_t         size;
    void          *mem;
    shmatt_t       nattch;
    pid_t          cpid, lpid;
    time_t         atime, dtime;
    int            removed;
};

static struct ipc_table shm_table;

/* Fill a new segment of *(size_t *)arg bytes. */
static int
shmseg_init(struct ipc_obj *o, void *arg)
{
    struct shmseg *s = (struct shmseg *)o;
    s->size = *(size_t *)arg;
    s->mem = calloc(1, s->size ? s->size : 1);
    if (!s->mem) {
        errno = ENOMEM;
        return -1;
    }
    s->cpid = getpid();
    return 0;
}

/* Check the size of a segment that exists. */
static int
shmseg_check(struct ipc_obj *o, void *arg)
{
    if (*(size_t *)arg > ((struct shmseg *)o)->size) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Get the segment of key, or make one of size bytes. */
int
shmget(key_t key, size_t size, int flag)
{
    return ipc_get(&shm_table, key, flag, sizeof(struct shmseg), shmseg_init, shmseg_check, &size);
}

/* Free a segment that was removed and has no attaches. */
static void
shm_release(int i)
{
    struct shmseg *s = (struct shmseg *)shm_table.slot[i];
    if (s && s->removed && s->nattch == 0) {
        shm_table.slot[i] = NULL;
        shm_table.seq[i]++;
        free(s->mem);
        free(s);
    }
}

/* Attach a segment: its memory. addr must be NULL or the address of the
 * segment. */
void *
shmat(int id, const void *addr, int flag)
{
    struct shmseg *s = (struct shmseg *)ipc_find(&shm_table, id);
    (void)flag;
    if (!s || s->removed) {
        errno = EINVAL;
        return (void *)-1;
    }
    if (addr && addr != s->mem) {
        errno = EINVAL;
        return (void *)-1;
    }
    s->nattch++;
    s->lpid = getpid();
    s->atime = time(NULL);
    return s->mem;
}

/* Detach the segment at addr. */
int
shmdt(const void *addr)
{
    int i;
    for (i = 0; i < IPC_MAX; i++) {
        struct shmseg *s = (struct shmseg *)shm_table.slot[i];
        if (s && s->mem == addr && s->nattch) {
            s->nattch--;
            s->lpid = getpid();
            s->dtime = time(NULL);
            shm_release(i);
            return 0;
        }
    }
    errno = EINVAL;
    return -1;
}

/* Get, set or remove a segment. A removed segment stays until the last
 * detach. */
int
shmctl(int id, int cmd, struct shmid_ds *buf)
{
    struct shmseg *s = (struct shmseg *)ipc_find(&shm_table, id);
    if (!s)
        return -1;
    switch (cmd) {
    case IPC_STAT:
        memset(buf, 0, sizeof(*buf));
        buf->shm_perm = s->obj.perm;
        buf->shm_segsz = s->size;
        buf->shm_lpid = s->lpid;
        buf->shm_cpid = s->cpid;
        buf->shm_nattch = s->nattch;
        buf->shm_atime = s->atime;
        buf->shm_dtime = s->dtime;
        buf->shm_ctime = s->obj.ctime;
        return 0;
    case IPC_SET:
        ipc_set(&s->obj, &buf->shm_perm);
        return 0;
    case IPC_RMID:
        s->removed = 1;
        s->obj.perm.key = IPC_PRIVATE;
        shm_release(id % IPC_MAX);
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
}

/*
 * Named objects of POSIX: semaphores and message queues have a name of
 * up to NAME_MAX bytes. A list keeps the named objects.
 */

struct named {
    struct named *next;
    int           kind; /* 's' (semaphore) or 'q' (queue) */
    int           refs; /* open handles */
    int           unlinked;
    char          name[NAME_MAX + 1];
};

static struct named *named_list;

/* Find the named object of kind with name. */
static struct named *
named_find(int kind, const char *name)
{
    struct named *n;
    for (n = named_list; n; n = n->next)
        if (n->kind == kind && !n->unlinked && !strcmp(n->name, name))
            return n;
    return NULL;
}

/* Check a name: it must be shorter than NAME_MAX. */
static int
named_check(const char *name)
{
    if (strlen(name) > NAME_MAX) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

/* Take the object n out of the list. */
static void
named_drop(struct named *n)
{
    struct named **p;
    for (p = &named_list; *p; p = &(*p)->next)
        if (*p == n) {
            *p = n->next;
            return;
        }
}

/*
 * POSIX semaphores. __count is the value. A named semaphore is in a
 * struct named_sem, and __fd is -2.
 */

struct named_sem {
    struct named n;
    sem_t        sem;
};

/* Start an unnamed semaphore. */
int
sem_init(sem_t *sem, int pshared, unsigned value)
{
    (void)pshared;
    if (value > SEM_VALUE_MAX) {
        errno = EINVAL;
        return -1;
    }
    sem->__count = (int)value;
    sem->__fd = -1;
    sem->__waiters = NULL;
    return 0;
}

/* End an unnamed semaphore. */
int
sem_destroy(sem_t *sem)
{
    if (sem->__fd != -1) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Take one from the count if the count is more than 0, or wait until
 * abstime (NULL: forever) for it. */
static int
sem_take(sem_t *sem, const struct timespec *abstime)
{
    unsigned sigs = __msdos_sig_count;
    while (sem->__count <= 0) {
        if (ipc_passed(abstime)) {
            errno = ETIMEDOUT;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    sem->__count--;
    return 0;
}

/* Wait for the semaphore. */
int
sem_wait(sem_t *sem)
{
    return sem_take(sem, NULL);
}

/* Wait for the semaphore until abstime. */
int
sem_timedwait(sem_t * restrict sem, const struct timespec * restrict abstime)
{
    if (sem->__count <= 0 && (abstime->tv_nsec < 0 || abstime->tv_nsec >= 1000000000L)) {
        errno = EINVAL;
        return -1;
    }
    return sem_take(sem, abstime);
}

/* Take the semaphore if it is free. */
int
sem_trywait(sem_t *sem)
{
    if (sem->__count <= 0) {
        errno = EAGAIN;
        return -1;
    }
    sem->__count--;
    return 0;
}

/* Give back the semaphore. */
int
sem_post(sem_t *sem)
{
    if (sem->__count >= SEM_VALUE_MAX) {
        errno = EOVERFLOW;
        return -1;
    }
    sem->__count++;
    return 0;
}

/* Get the value of the semaphore. */
int
sem_getvalue(sem_t * restrict sem, int * restrict value)
{
    *value = sem->__count;
    return 0;
}

/* Open or make a named semaphore. With O_CREAT, the mode and the value
 * follow. */
sem_t *
sem_open(const char *name, int oflag, ...)
{
    struct named_sem *s;
    unsigned          value = 0;
    if (named_check(name) < 0)
        return SEM_FAILED;
    s = (struct named_sem *)named_find('s', name);
    if (s) {
        if ((oflag & O_CREAT) && (oflag & O_EXCL)) {
            errno = EEXIST;
            return SEM_FAILED;
        }
        s->n.refs++;
        return &s->sem;
    }
    if (!(oflag & O_CREAT)) {
        errno = ENOENT;
        return SEM_FAILED;
    }
    if (oflag & O_CREAT) {
        va_list ap;
        va_start(ap, oflag);
        (void)va_arg(ap, int);
        value = va_arg(ap, unsigned);
        va_end(ap);
    }
    if (value > SEM_VALUE_MAX) {
        errno = EINVAL;
        return SEM_FAILED;
    }
    s = calloc(1, sizeof(*s));
    if (!s) {
        errno = ENOMEM;
        return SEM_FAILED;
    }
    s->n.kind = 's';
    s->n.refs = 1;
    strcpy(s->n.name, name);
    s->sem.__count = (int)value;
    s->sem.__fd = -2;
    s->n.next = named_list;
    named_list = &s->n;
    return &s->sem;
}

/* The named semaphore of sem. */
static struct named_sem *
sem_named(sem_t *sem)
{
    return (struct named_sem *)((char *)sem - offsetof(struct named_sem, sem));
}

/* Close a named semaphore. It goes away after sem_unlink and the last
 * close. */
int
sem_close(sem_t *sem)
{
    struct named_sem *s;
    if (sem->__fd != -2) {
        errno = EINVAL;
        return -1;
    }
    s = sem_named(sem);
    if (--s->n.refs == 0 && s->n.unlinked) {
        named_drop(&s->n);
        free(s);
    }
    return 0;
}

/* Remove the name of a semaphore. */
int
sem_unlink(const char *name)
{
    struct named_sem *s;
    if (named_check(name) < 0)
        return -1;
    s = (struct named_sem *)named_find('s', name);
    if (!s) {
        errno = ENOENT;
        return -1;
    }
    s->n.unlinked = 1;
    if (s->n.refs == 0) {
        named_drop(&s->n);
        free(s);
    }
    return 0;
}

/*
 * POSIX message queues. A queue keeps its messages in priority order; a
 * descriptor (mqd_t) has the queue and the O_NONBLOCK flag.
 */

struct mq_msg {
    struct mq_msg *next;
    unsigned       prio;
    size_t         len;
    char           data[];
};

struct mq_queue {
    struct named    n;
    struct mq_attr  attr;
    struct mq_msg  *head;
    struct sigevent notify;
    int             notify_set;
};

struct __mq {
    struct mq_queue *q;
    long             flags;
    int              open;
};

/* Open or make a queue. With O_CREAT, the mode and the attributes
 * (NULL: 10 messages of 1024 bytes) follow. */
mqd_t
mq_open(const char *name, int oflag, ...)
{
    struct mq_queue *q;
    struct __mq     *d;
    if (named_check(name) < 0)
        return (mqd_t)-1;
    q = (struct mq_queue *)named_find('q', name);
    if (q && (oflag & O_CREAT) && (oflag & O_EXCL)) {
        errno = EEXIST;
        return (mqd_t)-1;
    }
    if (!q) {
        struct mq_attr *a = NULL;
        if (!(oflag & O_CREAT)) {
            errno = ENOENT;
            return (mqd_t)-1;
        }
        va_list ap;
        va_start(ap, oflag);
        (void)va_arg(ap, int);
        a = va_arg(ap, struct mq_attr *);
        va_end(ap);
        if (a && (a->mq_maxmsg <= 0 || a->mq_msgsize <= 0)) {
            errno = EINVAL;
            return (mqd_t)-1;
        }
        q = calloc(1, sizeof(*q));
        if (!q) {
            errno = ENOMEM;
            return (mqd_t)-1;
        }
        q->n.kind = 'q';
        strcpy(q->n.name, name);
        q->attr.mq_maxmsg = a ? a->mq_maxmsg : 10;
        q->attr.mq_msgsize = a ? a->mq_msgsize : 1024;
        q->n.next = named_list;
        named_list = &q->n;
    }
    d = calloc(1, sizeof(*d));
    if (!d) {
        errno = ENOMEM;
        return (mqd_t)-1;
    }
    d->q = q;
    d->flags = oflag & O_NONBLOCK;
    d->open = 1;
    q->n.refs++;
    return d;
}

/* Check a queue descriptor. */
static int
mq_check(mqd_t d)
{
    if (!d || d == (mqd_t)-1 || !d->open) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

/* Free a queue and its messages. */
static void
mq_free(struct mq_queue *q)
{
    while (q->head) {
        struct mq_msg *m = q->head;
        q->head = m->next;
        free(m);
    }
    named_drop(&q->n);
    free(q);
}

/* Close a queue descriptor. */
int
mq_close(mqd_t d)
{
    struct mq_queue *q;
    if (mq_check(d) < 0)
        return -1;
    q = d->q;
    d->open = 0;
    free(d);
    if (--q->n.refs == 0 && q->n.unlinked)
        mq_free(q);
    return 0;
}

/* Remove the name of a queue. */
int
mq_unlink(const char *name)
{
    struct mq_queue *q;
    if (named_check(name) < 0)
        return -1;
    q = (struct mq_queue *)named_find('q', name);
    if (!q) {
        errno = ENOENT;
        return -1;
    }
    q->n.unlinked = 1;
    if (q->n.refs == 0)
        mq_free(q);
    return 0;
}

/* Get the attributes of a queue. */
int
mq_getattr(mqd_t d, struct mq_attr *attr)
{
    if (mq_check(d) < 0)
        return -1;
    *attr = d->q->attr;
    attr->mq_flags = d->flags;
    return 0;
}

/* Set the O_NONBLOCK flag of a descriptor. */
int
mq_setattr(mqd_t d, const struct mq_attr * restrict attr, struct mq_attr * restrict old)
{
    if (mq_check(d) < 0)
        return -1;
    if (old)
        mq_getattr(d, old);
    d->flags = attr->mq_flags & O_NONBLOCK;
    return 0;
}

/* Ask for a signal when a message comes to an empty queue. */
int
mq_notify(mqd_t d, const struct sigevent *ev)
{
    if (mq_check(d) < 0)
        return -1;
    if (!ev) {
        d->q->notify_set = 0;
        return 0;
    }
    if (d->q->notify_set) {
        errno = EBUSY;
        return -1;
    }
    d->q->notify = *ev;
    d->q->notify_set = 1;
    return 0;
}

/* Put a message on a queue, after the messages of the same or a higher
 * priority. */
int
mq_send(mqd_t d, const char *msg, size_t len, unsigned prio)
{
    unsigned         sigs = __msdos_sig_count;
    struct mq_queue *q;
    struct mq_msg   *m, **p;
    int              was_empty;
    if (mq_check(d) < 0)
        return -1;
    q = d->q;
    if ((long)len > q->attr.mq_msgsize) {
        errno = EMSGSIZE;
        return -1;
    }
    while (q->attr.mq_curmsgs >= q->attr.mq_maxmsg) {
        if (d->flags & O_NONBLOCK) {
            errno = EAGAIN;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    m = malloc(sizeof(*m) + len);
    if (!m) {
        errno = ENOMEM;
        return -1;
    }
    m->prio = prio;
    m->len = len;
    memcpy(m->data, msg, len);
    for (p = &q->head; *p && (*p)->prio >= prio; p = &(*p)->next)
        ;
    m->next = *p;
    *p = m;
    was_empty = q->attr.mq_curmsgs == 0;
    q->attr.mq_curmsgs++;
    if (was_empty && q->notify_set) {
        q->notify_set = 0;
        if (q->notify.sigev_notify == SIGEV_SIGNAL)
            sigqueue(getpid(), q->notify.sigev_signo, q->notify.sigev_value);
    }
    return 0;
}

/* Take the first message (the highest priority) from a queue. */
ssize_t
mq_receive(mqd_t d, char *msg, size_t len, unsigned *prio)
{
    unsigned         sigs = __msdos_sig_count;
    struct mq_queue *q;
    struct mq_msg   *m;
    ssize_t          n;
    if (mq_check(d) < 0)
        return -1;
    q = d->q;
    if ((long)len < q->attr.mq_msgsize) {
        errno = EMSGSIZE;
        return -1;
    }
    while (!q->head) {
        if (d->flags & O_NONBLOCK) {
            errno = EAGAIN;
            return -1;
        }
        if (ipc_wait(sigs) < 0)
            return -1;
    }
    m = q->head;
    q->head = m->next;
    q->attr.mq_curmsgs--;
    memcpy(msg, m->data, m->len);
    if (prio)
        *prio = m->prio;
    n = (ssize_t)m->len;
    free(m);
    return n;
}
