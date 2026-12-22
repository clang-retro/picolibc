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
 * The user, group, process group and session calls. DOS has one user,
 * who is root (user and group 0), and one session. Each program is the
 * leader of its own process group and session. The calls that set an ID
 * succeed when the ID does not change; for root this is also true of a
 * change to a different ID, so the calls succeed and do nothing.
 */

#include "local-msdos.h"
#include <sys/select.h>
#include <sys/stat.h>
#include <unistd.h>

/* The effective user ID: root. */
uid_t
geteuid(void)
{
    return 0;
}

/* The real group ID: root. */
gid_t
getgid(void)
{
    return 0;
}

/* The effective group ID: root. */
gid_t
getegid(void)
{
    return 0;
}

/* Set the user ID. Root can set any ID; DOS keeps no IDs. */
int
setuid(uid_t uid)
{
    (void)uid;
    return 0;
}

/* Set the group ID. Root can set any ID; DOS keeps no IDs. */
int
setgid(gid_t gid)
{
    (void)gid;
    return 0;
}

/* Set the real and effective user IDs. */
int
setreuid(uid_t ruid, uid_t euid)
{
    (void)ruid;
    (void)euid;
    return 0;
}

/* Set the real and effective group IDs. */
int
setregid(gid_t rgid, gid_t egid)
{
    (void)rgid;
    (void)egid;
    return 0;
}

/* The supplementary groups: one, group 0. */
int
getgroups(int size, gid_t list[])
{
    if (size == 0)
        return 1;
    if (size < 0) {
        errno = EINVAL;
        return -1;
    }
    list[0] = 0;
    return 1;
}

/* The parent: the PSP segment of the parent program, from offset 16h of
 * the PSP. */
pid_t
getppid(void)
{
    uint16_t parent;
#ifdef __MSDOS_KERNEL
    /* A child of a process kernel session (kernel.c). */
    if (__msdos_kppid)
        return __msdos_kppid;
#endif
    __msdos_fromfar(&parent, __msdos_psp, 0x16, sizeof(parent));
    return parent;
}

/* The process group of this process. */
pid_t
getpgrp(void)
{
    return getpgid(0);
}

/* The process group of process pid (0 is this process). In a session of
 * the process kernel of dos-sdk (kernel.c) the kernel keeps the groups;
 * else only this process is known. */
pid_t
getpgid(pid_t pid)
{
#ifdef __MSDOS_KERNEL
    if (__msdos_ksession) {
        uint16_t bx = (uint16_t)pid, cx = 0, dx = 0;
        return __msdos_kernel_call(__MSDOS_KGETPGID, &bx, &cx, &dx);
    }
#endif
    if (pid != 0 && pid != getpid()) {
        errno = ESRCH;
        return -1;
    }
    return getpid();
}

/* Set the process group. With the process kernel, this starts a session;
 * without it, the process is already the leader of its group. */
int
setpgid(pid_t pid, pid_t pgid)
{
#ifdef __MSDOS_KERNEL
    if (__msdos_kernel_session()) {
        uint16_t bx = (uint16_t)pid, cx = (uint16_t)pgid, dx = 0;
        return __msdos_kernel_call(__MSDOS_KSETPGID, &bx, &cx, &dx) < 0 ? -1 : 0;
    }
#endif
    if ((pid != 0 && pid != getpid()) || (pgid != 0 && pgid != getpid())) {
        errno = pid != 0 && pid != getpid() ? ESRCH : EPERM;
        return -1;
    }
    return 0;
}

/* Make this process the leader of a process group (System V form). */
int
setpgrp(void)
{
    return setpgid(0, 0);
}

/* The session of process pid (0 is this process). */
pid_t
getsid(pid_t pid)
{
    return getpgid(pid);
}

/* Make a session. The process already leads its group, so POSIX gives
 * EPERM. */
pid_t
setsid(void)
{
    errno = EPERM;
    return -1;
}

/* The foreground process group of the terminal fd: this process. */
pid_t
tcgetpgrp(int fd)
{
    if (!isatty(fd)) {
        errno = ENOTTY;
        return -1;
    }
    return getpid();
}

/* Set the foreground process group of the terminal fd. Only this
 * process can be in the foreground. */
int
tcsetpgrp(int fd, pid_t pgrp)
{
    if (!isatty(fd)) {
        errno = ENOTTY;
        return -1;
    }
    if (pgrp != getpid()) {
        errno = EPERM;
        return -1;
    }
    return 0;
}

/* Change the owner of a file. DOS files have no owner: check that the
 * file is there, and do nothing. */
int
chown(const char *path, uid_t owner, gid_t group)
{
    struct stat st;
    (void)owner;
    (void)group;
    return stat(path, &st);
}

/* Change the owner of a link: the same as chown, as DOS has no links. */
int
lchown(const char *path, uid_t owner, gid_t group)
{
    return chown(path, owner, group);
}

/* Change the owner of the open file fd. */
int
fchown(int fd, uid_t owner, gid_t group)
{
    struct stat st;
    (void)owner;
    (void)group;
    return fstat(fd, &st);
}

/* An ID for this computer. DOS has none: use a fixed value. */
long
gethostid(void)
{
    return 0x7f000001L;
}

/* Change the priority of the process. DOS runs one process, so the
 * priority has no effect. Return the new nice value (0). */
int
nice(int incr)
{
    (void)incr;
    return 0;
}

/* The size of the descriptor table: all the descriptors that select can
 * use. */
int
getdtablesize(void)
{
    return FD_SETSIZE;
}
