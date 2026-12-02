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

#ifndef _SYS_SEM_H_
#define _SYS_SEM_H_

#include <sys/ipc.h>

_BEGIN_STD_C

/* System V semaphores. */

#define SEM_UNDO 010000 /* undo the change when the process exits */

/* The semctl commands. */
#define GETNCNT 3 /* get the number of processes that wait for an increase */
#define GETPID  4 /* get the process of the last semop */
#define GETVAL  5 /* get the value */
#define GETALL  6 /* get all the values */
#define GETZCNT 7 /* get the number of processes that wait for zero */
#define SETVAL  8 /* set the value */
#define SETALL  9 /* set all the values */

/* The state of a semaphore set. */
struct semid_ds {
    struct ipc_perm sem_perm;  /* permissions */
    unsigned short  sem_nsems; /* number of semaphores in the set */
    time_t          sem_otime; /* time of the last semop */
    time_t          sem_ctime; /* time of the last change */
};

/* One operation of semop. */
struct sembuf {
    unsigned short sem_num; /* semaphore number */
    short          sem_op;  /* operation */
    short          sem_flg; /* IPC_NOWAIT and SEM_UNDO */
};

int semctl(int, int, int, ...);
int semget(key_t, int, int);
int semop(int, struct sembuf *, size_t);

_END_STD_C

#endif /* _SYS_SEM_H_ */
