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
 * posix_spawn and posix_spawnp, with their file actions and attributes.
 *
 * With the process kernel of dos-sdk (KERNEL.COM), the program forks: the
 * child does the file actions and the attributes, then runs the program in
 * place of itself (spawn.c, P_OVERLAY), and the parent continues at once.
 * Without the kernel, DOS runs one program at a time: the program does the
 * file actions on its own handles, runs the program to its end, and puts
 * its handles back. waitpid then gives the exit code (waitpid.c).
 */

#include "local-msdos.h"
#include <fcntl.h>
#include <process.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/sched.h>
#include <unistd.h>

/* One file action. */
struct action {
    enum { ACT_OPEN, ACT_CLOSE, ACT_DUP2 } kind;
    int    fd, newfd; /* the descriptor, and the new one of ACT_DUP2 */
    char  *path;      /* the file of ACT_OPEN, with its flags and mode */
    int    oflag;
    mode_t mode;
};

/* The file actions: a list that grows. */
struct __posix_spawn_file_actions {
    size_t         count, size;
    struct action *list;
};

/* The attributes. */
struct __posix_spawnattr {
    short              flags;
    pid_t              pgroup;
    sigset_t           sigdefault, sigmask;
    int                policy;
    struct sched_param param;
};

/* Make the attributes in *ATTR, all clear. */
int
posix_spawnattr_init(posix_spawnattr_t *attr)
{
    *attr = calloc(1, sizeof(**attr));
    return *attr ? 0 : ENOMEM;
}

/* Free the attributes in *ATTR. */
int
posix_spawnattr_destroy(posix_spawnattr_t *attr)
{
    free(*attr);
    *attr = NULL;
    return 0;
}

/* The get and set functions of each attribute. */
#define ATTR(NAME, FIELD, TYPE)                                                            \
    int posix_spawnattr_get##NAME(const posix_spawnattr_t * restrict a, TYPE * restrict v) \
    {                                                                                      \
        *v = (*a)->FIELD;                                                                  \
        return 0;                                                                          \
    }                                                                                      \
    int posix_spawnattr_set##NAME(posix_spawnattr_t *a, TYPE v)                            \
    {                                                                                      \
        (*a)->FIELD = v;                                                                   \
        return 0;                                                                          \
    }
ATTR(flags, flags, short)
ATTR(pgroup, pgroup, pid_t)
ATTR(schedpolicy, policy, int)
#undef ATTR

/* The get and set functions of each attribute that is a structure. */
#define ATTRP(NAME, FIELD, TYPE)                                                           \
    int posix_spawnattr_get##NAME(const posix_spawnattr_t * restrict a, TYPE * restrict v) \
    {                                                                                      \
        *v = (*a)->FIELD;                                                                  \
        return 0;                                                                          \
    }                                                                                      \
    int posix_spawnattr_set##NAME(posix_spawnattr_t * restrict a, const TYPE * restrict v) \
    {                                                                                      \
        (*a)->FIELD = *v;                                                                  \
        return 0;                                                                          \
    }
ATTRP(sigdefault, sigdefault, sigset_t)
ATTRP(sigmask, sigmask, sigset_t)
ATTRP(schedparam, param, struct sched_param)
#undef ATTRP

/* Make the file actions in *FA, with no action. */
int
posix_spawn_file_actions_init(posix_spawn_file_actions_t *fa)
{
    *fa = calloc(1, sizeof(**fa));
    return *fa ? 0 : ENOMEM;
}

/* Free the file actions in *FA. */
int
posix_spawn_file_actions_destroy(posix_spawn_file_actions_t *fa)
{
    for (size_t i = 0; i < (*fa)->count; i++)
        free((*fa)->list[i].path);
    free((*fa)->list);
    free(*fa);
    *fa = NULL;
    return 0;
}

/* Add action A to the file actions in *FA. Returns 0 or an error number. */
static int
add(posix_spawn_file_actions_t *fa, const struct action *a)
{
    struct __posix_spawn_file_actions *f = *fa;
    if (a->fd < 0 || a->newfd < 0)
        return EBADF;
    if (f->count == f->size) {
        size_t         size = f->size ? f->size * 2 : 4;
        struct action *list = realloc(f->list, size * sizeof(*list));
        if (!list)
            return ENOMEM;
        f->list = list;
        f->size = size;
    }
    f->list[f->count++] = *a;
    return 0;
}

/* Add: open PATH with OFLAG and MODE as descriptor FD. */
int
posix_spawn_file_actions_addopen(posix_spawn_file_actions_t * restrict fa, int fd,
                                 const char * restrict path, int oflag, mode_t mode)
{
    struct action a = { ACT_OPEN, fd, 0, strdup(path), oflag, mode };
    if (!a.path)
        return ENOMEM;
    int err = add(fa, &a);
    if (err)
        free(a.path);
    return err;
}

/* Add: close descriptor FD. */
int
posix_spawn_file_actions_addclose(posix_spawn_file_actions_t *fa, int fd)
{
    struct action a = { ACT_CLOSE, fd, 0, NULL, 0, 0 };
    return add(fa, &a);
}

/* Add: make NEWFD a copy of descriptor FD. */
int
posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *fa, int fd, int newfd)
{
    struct action a = { ACT_DUP2, fd, newfd, NULL, 0, 0 };
    return add(fa, &a);
}

/* Do action A on the handles of the program. Returns 0 or -1. */
static int
do_action(const struct action *a)
{
    switch (a->kind) {
    case ACT_OPEN: {
        int fd = open(a->path, a->oflag, a->mode);
        if (fd < 0 || fd == a->fd)
            return fd < 0 ? -1 : 0;
        int r = dup2(fd, a->fd);
        close(fd);
        return r < 0 ? -1 : 0;
    }
    case ACT_CLOSE:
        /* A descriptor that is already closed is not an error. */
        close(a->fd);
        return 0;
    default:
        return dup2(a->fd, a->newfd) < 0 ? -1 : 0;
    }
}

/* The descriptor that action A changes. */
static int
target(const struct action *a)
{
    return a->kind == ACT_DUP2 ? a->newfd : a->fd;
}

/* Find the program and make its command tail in PATH and TAIL (128 bytes
 * each). Returns 0 or an error number. */
static int
prepare(char *path, char *tail, const char *name, char * const argv[], int search)
{
    if (__msdos_find_program(path, 128, name, search) < 0 || __msdos_make_tail(tail, argv) < 0)
        return errno;
    return 0;
}

#ifdef __MSDOS_KERNEL
/* In the child of a fork: do the attributes and the file actions, then run
 * the program in place of this process. Does not return. */
static void __attribute__((__noreturn__))
child(const char *path, const char *tail, const posix_spawn_file_actions_t *fa,
      const posix_spawnattr_t *attr, char * const envp[])
{
    if (attr && *attr) {
        const struct __posix_spawnattr *a = *attr;
        if ((a->flags & POSIX_SPAWN_SETPGROUP) && setpgid(0, a->pgroup) < 0)
            _exit(127);
        if (a->flags & POSIX_SPAWN_SETSIGDEF)
            for (int sig = 1; sig < _NSIG; sig++)
                if (sigismember(&a->sigdefault, sig) == 1)
                    signal(sig, SIG_DFL);
        if (a->flags & POSIX_SPAWN_SETSIGMASK)
            sigprocmask(SIG_SETMASK, &a->sigmask, NULL);
    }
    for (size_t i = 0; fa && *fa && i < (*fa)->count; i++)
        if (do_action(&(*fa)->list[i]) < 0)
            _exit(127);
    __msdos_exec(P_OVERLAY, path, tail, envp);
    _exit(127);
}
#endif

/* Run the program PATH (TAIL as its command tail) to its end, with the file
 * actions FA done on the handles of this program; then put the handles
 * back. Returns 0 or an error number, and the process ID in *PID. */
static int
run_now(pid_t *pid, const char *path, const char *tail, const posix_spawn_file_actions_t *fa,
        char * const envp[])
{
    size_t n = fa && *fa ? (*fa)->count : 0;
    int   *saved = n ? malloc(n * sizeof(int)) : NULL;
    if (n && !saved)
        return ENOMEM;
    int err = 0;
    /* Keep a copy of each descriptor that an action changes. */
    for (size_t i = 0; i < n; i++)
        saved[i] = dup(target(&(*fa)->list[i]));
    size_t done = 0;
    while (done < n && do_action(&(*fa)->list[done]) == 0)
        done++;
    int status = -1;
    if (done < n)
        err = errno;
    else if ((status = __msdos_exec(P_WAIT, path, tail, envp)) < 0)
        err = errno;
    /* Put the descriptors back, the last change first. */
    for (size_t i = n; i-- > 0;) {
        int fd = target(&(*fa)->list[i]);
        if (saved[i] >= 0) {
            dup2(saved[i], fd);
            close(saved[i]);
        } else {
            close(fd);
        }
    }
    free(saved);
    if (!err) {
        pid_t p = __msdos_spawn_done((status & 0xff) << 8);
        if (p < 0)
            err = EAGAIN;
        else if (pid)
            *pid = p;
    }
    return err;
}

/* posix_spawn and posix_spawnp: SEARCH tells whether to look in the PATH. */
static int
spawn(pid_t *pid, const char *name, const posix_spawn_file_actions_t *fa,
      const posix_spawnattr_t *attr, char * const argv[], char * const envp[], int search)
{
    char path[128], tail[128];
    int  err = prepare(path, tail, name, argv, search);
    if (err)
        return err;
#ifdef __MSDOS_KERNEL
    if (__msdos_kernel_session()) {
        /* What the program wrote comes before what the child writes. */
        fflush(stdout);
        fflush(stderr);
        pid_t c = fork();
        if (c < 0)
            return errno;
        if (c == 0)
            child(path, tail, fa, attr, envp);
        if (pid)
            *pid = c;
        return 0;
    }
#endif
    (void)attr;
    return run_now(pid, path, tail, fa, envp);
}

/* Start program PATH with ARGV and ENVP. */
int
posix_spawn(pid_t * restrict pid, const char * restrict path, const posix_spawn_file_actions_t *fa,
            const posix_spawnattr_t * restrict attr, char * const argv[], char * const envp[])
{
    return spawn(pid, path, fa, attr, argv, envp, 0);
}

/* Start program FILE, from the PATH too, with ARGV and ENVP. */
int
posix_spawnp(pid_t * restrict pid, const char * restrict file, const posix_spawn_file_actions_t *fa,
             const posix_spawnattr_t * restrict attr, char * const argv[], char * const envp[])
{
    return spawn(pid, file, fa, attr, argv, envp, 1);
}
