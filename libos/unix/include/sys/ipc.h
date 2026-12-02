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

#ifndef _SYS_IPC_H_
#define _SYS_IPC_H_

#include <sys/cdefs.h>
#include <sys/types.h>

_BEGIN_STD_C

/*
 * System V IPC. The values are the SVR4 values. The OS layer changes
 * them, and the structures, to the kernel form.
 */

/* The owner and the permissions of an IPC object. */
struct ipc_perm {
    uid_t          uid;  /* owner user ID */
    gid_t          gid;  /* owner group ID */
    uid_t          cuid; /* creator user ID */
    gid_t          cgid; /* creator group ID */
    mode_t         mode; /* read and write permissions */
    unsigned short seq;  /* slot sequence number */
    key_t          key;  /* key */
};

#define IPC_CREAT   0001000 /* make the entry if the key does not exist */
#define IPC_EXCL    0002000 /* fail if the key exists */
#define IPC_NOWAIT  0004000 /* do not wait */

#define IPC_PRIVATE ((key_t)0) /* a private key */

#define IPC_RMID    10 /* remove the identifier */
#define IPC_SET     11 /* set the options */
#define IPC_STAT    12 /* get the options */

key_t ftok(const char *, int);

_END_STD_C

#endif /* _SYS_IPC_H_ */
