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
#include <grp.h>
#include <limits.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <ulimit.h>
#include <unistd.h>

#ifndef NGROUPS_MAX
#define NGROUPS_MAX 16
#endif

/*
 * Processes, users and groups on IRIX and Solaris.
 */

/* Make a child process with the kernel call. Return 0 in the child. */
pid_t
__unix_fork(void)
{
    svr4_reg_t child = 0;
    long       pid;

#if SVR4_SOLARIS
    /* Solaris 10 and later make processes with forksys(0, flags). */
    if (svr4_minor() >= 10)
        pid = (long)svr4_syscall6(SYS_sol_forksys, 0, 0, 0, 0, 0, 0, &child);
    else
#endif
        pid = (long)svr4_syscall6(SYS_fork, 0, 0, 0, 0, 0, 0, &child);
    if (pid < 0)
        return -1;
    /* The second result is 1 in the child. */
    return child ? 0 : (pid_t)pid;
}

/* Replace the program of the process. */
int
execve(const char *path, char * const argv[], char * const envp[])
{
    return (int)svr4_call3(SYS_execve, path, argv, envp);
}

/* Return the process ID. */
pid_t
getpid(void)
{
    return (pid_t)svr4_call0(SVR4(1020, 20));
}

/* Return the process ID of the parent. */
pid_t
getppid(void)
{
    svr4_reg_t ppid;
    if (svr4_syscall6(SVR4(1020, 20), 0, 0, 0, 0, 0, 0, &ppid) < 0)
        return -1;
    return (pid_t)ppid;
}

/* Return the real user ID. */
uid_t
getuid(void)
{
    return (uid_t)svr4_call0(SYS_getuid);
}

/* Return the effective user ID. */
uid_t
geteuid(void)
{
    svr4_reg_t e;
    svr4_syscall6(SYS_getuid, 0, 0, 0, 0, 0, 0, &e);
    return (uid_t)e;
}

/* Return the real group ID. */
gid_t
getgid(void)
{
    return (gid_t)svr4_call0(SYS_getgid);
}

/* Return the effective group ID. */
gid_t
getegid(void)
{
    svr4_reg_t e;
    svr4_syscall6(SYS_getgid, 0, 0, 0, 0, 0, 0, &e);
    return (gid_t)e;
}

/* Set the user IDs. */
int
setuid(uid_t uid)
{
    return (int)svr4_call1(SYS_setuid, uid);
}

/* Set the group IDs. */
int
setgid(gid_t gid)
{
    return (int)svr4_call1(SYS_setgid, gid);
}

/* Set the real and effective user IDs. -1 keeps an ID. */
int
setreuid(uid_t ruid, uid_t euid)
{
    return (int)svr4_call2(SYS_setreuid, (long)(int)ruid, (long)(int)euid);
}

/* Set the real and effective group IDs. -1 keeps an ID. */
int
setregid(gid_t rgid, gid_t egid)
{
    return (int)svr4_call2(SYS_setregid, (long)(int)rgid, (long)(int)egid);
}

/* Set the effective user ID. */
int
seteuid(uid_t euid)
{
#if SVR4_SOLARIS
    return (int)svr4_call1(SYS_sol_seteuid, euid);
#else
    return setreuid((uid_t)-1, euid);
#endif
}

/* Set the effective group ID. */
int
setegid(gid_t egid)
{
#if SVR4_SOLARIS
    return (int)svr4_call1(SYS_sol_setegid, egid);
#else
    return setregid((gid_t)-1, egid);
#endif
}

/* The kernel gid_t is 32 bits on both systems. */
int
getgroups(int n, gid_t list[])
{
    int32_t k[NGROUPS_MAX];
    long    r;
    int     i;

    if (n < 0) {
        errno = EINVAL;
        return -1;
    }
    if (n > NGROUPS_MAX)
        n = NGROUPS_MAX;
#if SVR4_SOLARIS
    r = svr4_call2(SYS_sol_getgroups, n, k);
#else
    r = svr4_call3(SYS_irix_syssgi, SGI_GETGROUPS, n, k);
#endif
    if (r < 0)
        return -1;
    for (i = 0; i < r && i < n; i++)
        list[i] = (gid_t)k[i];
    return (int)r;
}

/* Set the supplementary group IDs. */
int
setgroups(int n, const gid_t *list)
{
    int32_t k[NGROUPS_MAX];
    int     i;
    if (n < 0 || n > NGROUPS_MAX) {
        errno = EINVAL;
        return -1;
    }
    for (i = 0; i < n; i++)
        k[i] = (int32_t)list[i];
#if SVR4_SOLARIS
    return (int)svr4_call2(SYS_sol_setgroups, n, k);
#else
    return (int)svr4_call3(SYS_irix_syssgi, SGI_SETGROUPS, n, k);
#endif
}

/* Return the process group ID. */
pid_t
getpgrp(void)
{
    return (pid_t)svr4_call1(SYS_pgrpsys, 0);
}

/* Make a new session and process group (System V setpgrp). */
pid_t
setpgrp(void)
{
    return (pid_t)svr4_call1(SYS_pgrpsys, 1);
}

/* Return the session ID of a process. */
pid_t
getsid(pid_t pid)
{
#if SVR4_IRIX
    return (pid_t)svr4_call2(SYS_irix_syssgi, SGI_GETSID, pid);
#else
    return (pid_t)svr4_call2(SYS_pgrpsys, 2, pid);
#endif
}

/* Make a new session. */
pid_t
setsid(void)
{
#if SVR4_IRIX
    return (pid_t)svr4_call1(SYS_irix_syssgi, SGI_SETSID);
#else
    return (pid_t)svr4_call1(SYS_pgrpsys, 3);
#endif
}

/* Return the process group ID of a process. */
pid_t
getpgid(pid_t pid)
{
#if SVR4_IRIX
    return (pid_t)svr4_call1(SYS_irix_getpgid, pid);
#else
    return (pid_t)svr4_call2(SYS_pgrpsys, 4, pid);
#endif
}

/* Set the process group ID of a process. */
int
setpgid(pid_t pid, pid_t pgid)
{
#if SVR4_IRIX
    return (int)svr4_call2(SYS_irix_setpgid, pid, pgid);
#else
    return (int)svr4_call3(SYS_pgrpsys, 5, pid, pgid);
#endif
}

/* Wait for a child with waitid; give the kernel siginfo_t in *k. The
 * wait blocks the whole process, so other threads do not run. */
static int
svr4_waitid(int idtype, long id, struct svr4_siginfo *k, int koptions)
{
    memset(k, 0, sizeof(*k));
    return svr4_call4(SYS_waitid, idtype, id, k, koptions) == 0 ? 0 : -1;
}

/* Kernel options for the waitpid options. */
static int
wait_options(int options)
{
    int k = SVR4_WEXITED | SVR4_WTRAPPED;
    if (options & WNOHANG)
        k |= SVR4_WNOHANG;
    if (options & WUNTRACED)
        k |= SVR4_WSTOPPED;
    if (options & WCONTINUED)
        k |= SVR4_WCONTINUED;
    return k;
}

/* Wait for a child process to change state. */
pid_t
waitpid(pid_t pid, int *status, int options)
{
    struct svr4_siginfo k;
    int                 idtype;
    long                id;

    if (pid == -1) {
        idtype = SVR4_P_ALL;
        id = 0;
    } else if (pid == 0) {
        idtype = SVR4_P_PGID;
        id = getpgrp();
    } else if (pid < -1) {
        idtype = SVR4_P_PGID;
        id = -pid;
    } else {
        idtype = SVR4_P_PID;
        id = pid;
    }
    if (svr4_waitid(idtype, id, &k, wait_options(options)) < 0)
        return -1;
    if (k.u.chld.pid == 0)
        return 0; /* WNOHANG, and no child changed state */
    if (status)
        *status = __svr4_wait_status(&k);
    return k.u.chld.pid;
}

/* Wait for a child process, and get its resource use. */
pid_t
wait3(int *status, int options, struct rusage *ru)
{
    pid_t pid = waitpid(-1, status, options);
    if (pid > 0 && ru)
        getrusage(RUSAGE_CHILDREN, ru);
    return pid;
}

/* Wait for a child process, and get a siginfo_t. */
int
waitid(idtype_t idtype, id_t id, siginfo_t *info, int options)
{
    struct svr4_siginfo k;
    int                 kid, kopt = 0;

    switch (idtype) {
    case P_PID:
        kid = SVR4_P_PID;
        break;
    case P_PGID:
        kid = SVR4_P_PGID;
        break;
    case P_ALL:
        kid = SVR4_P_ALL;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    if (options & WEXITED)
        kopt |= SVR4_WEXITED;
    if (options & WSTOPPED)
        kopt |= SVR4_WSTOPPED;
    if (options & WCONTINUED)
        kopt |= SVR4_WCONTINUED;
    if (options & WNOHANG)
        kopt |= SVR4_WNOHANG;
    if (options & WNOWAIT)
        kopt |= SVR4_WNOWAIT;
    if (svr4_waitid(kid, (long)id, &k, kopt) < 0)
        return -1;
    if (k.u.chld.pid == 0 && k.si_signo == 0) {
        memset(info, 0, sizeof(*info));
        return 0;
    }
    __svr4_siginfo_from_kernel(info, &k);
    return 0;
}

/* Make a pipe. */
int
pipe(int fds[2])
{
    svr4_reg_t r2 = -1;
    int        k[2] = { -1, -1 };
    long       r;

    /* Solaris 11 and illumos take an array and flags, and write the
     * descriptors in it. The older kernels give them as two results. */
    r = (long)svr4_syscall6(SYS_pipe, R(k), 0, 0, 0, 0, 0, &r2);
    if (r < 0)
        return -1;
    if (k[0] != -1) {
        fds[0] = k[0];
        fds[1] = k[1];
    } else {
        fds[0] = (int)r;
        fds[1] = (int)r2;
    }
    return 0;
}

/* Duplicate a file descriptor. */
int
dup(int fd)
{
    return (int)svr4_call1(SYS_dup, fd);
}

/* Change the nice value of the process. Return the new value. */
int
nice(int incr)
{
    long r;
    errno = 0;
    r = svr4_call1(SYS_nice, incr);
    if (r < 0 && errno)
        return -1;
    /* The kernel gives the new nice value, 0 to 39. */
    return (int)r - 20;
}

/* Get the process times. */
clock_t
times(struct tms *buf)
{
    /* The kernel's struct tms has four kernel clock_t values. */
    svr4_clock_t k[4];
    long         r = svr4_call1(SYS_times, k);
    if (r == -1 && errno)
        return (clock_t)-1;
    buf->tms_utime = (clock_t)k[0];
    buf->tms_stime = (clock_t)k[1];
    buf->tms_cutime = (clock_t)k[2];
    buf->tms_cstime = (clock_t)k[3];
    return (clock_t)r;
}

/* Get or set the file size limit. */
long
ulimit(int cmd, ...)
{
    __builtin_va_list ap;
    long              arg;
    __builtin_va_start(ap, cmd);
    arg = __builtin_va_arg(ap, long);
    __builtin_va_end(ap);
    return svr4_call2(SYS_ulimit, cmd, arg);
}

/* The kernel resource numbers: the same as picolibc's (RLIMIT_CPU 0 to
 * RLIMIT_AS 6). */
#if SVR4_IRIX
/* getrlimit64: two 64-bit values, RLIM64_INFINITY is all ones. */
typedef unsigned long long svr4_rlim_t;
#define K_RLIM_INFINITY 0xffffffffffffffffULL
#else
typedef unsigned long svr4_rlim_t;
#define K_RLIM_INFINITY 0x7fffffffUL
#endif

/* Get a resource limit. */
int
getrlimit(int resource, struct rlimit *rl)
{
    svr4_rlim_t k[2];
    if (svr4_call2(SYS_getrlimit, resource, k) < 0)
        return -1;
    rl->rlim_cur = k[0] >= K_RLIM_INFINITY ? RLIM_INFINITY : (rlim_t)k[0];
    rl->rlim_max = k[1] >= K_RLIM_INFINITY ? RLIM_INFINITY : (rlim_t)k[1];
    return 0;
}

/* Set a resource limit. */
int
setrlimit(int resource, const struct rlimit *rl)
{
    svr4_rlim_t k[2];
    k[0] = rl->rlim_cur >= (rlim_t)K_RLIM_INFINITY ? K_RLIM_INFINITY : (svr4_rlim_t)rl->rlim_cur;
    k[1] = rl->rlim_max >= (rlim_t)K_RLIM_INFINITY ? K_RLIM_INFINITY : (svr4_rlim_t)rl->rlim_max;
    return (int)svr4_call2(SYS_setrlimit, resource, k);
}

/* The kernel struct rusage: two timevals of longs, then 14 longs. */
struct svr4_rusage {
    long utime_sec, utime_usec;
    long stime_sec, stime_usec;
    long other[14];
};

/* Get the resource use of the process or of its children. */
int
getrusage(int who, struct rusage *ru)
{
    struct svr4_rusage k;
    long               r;
    memset(&k, 0, sizeof(k));
#if SVR4_IRIX
    r = svr4_call3(SYS_irix_syssgi, SGI_RUSAGE, who == RUSAGE_CHILDREN ? -1 : 0, &k);
#else
    r = svr4_call2(SYS_sol_rusagesys, who == RUSAGE_CHILDREN ? 1 : 0, &k);
#endif
    if (r < 0) {
        /* Use times() when the kernel does not have the call. */
        struct tms t;
        long       hz = sysconf(_SC_CLK_TCK);
        if (times(&t) == (clock_t)-1)
            return -1;
        clock_t u = who == RUSAGE_CHILDREN ? t.tms_cutime : t.tms_utime;
        clock_t s = who == RUSAGE_CHILDREN ? t.tms_cstime : t.tms_stime;
        k.utime_sec = u / hz;
        k.utime_usec = (u % hz) * (1000000 / hz);
        k.stime_sec = s / hz;
        k.stime_usec = (s % hz) * (1000000 / hz);
    }
    memset(ru, 0, sizeof(*ru));
    ru->ru_utime.tv_sec = k.utime_sec;
    ru->ru_utime.tv_usec = k.utime_usec;
    ru->ru_stime.tv_sec = k.stime_sec;
    ru->ru_stime.tv_usec = k.stime_usec;
    return 0;
}

/* The priority of this process is its nice value. Other processes are
 * not supported: SVR4 sets them with priocntl. */
int
getpriority(int which, id_t who)
{
    if (which != PRIO_PROCESS || (who != 0 && who != (id_t)getpid())) {
        errno = which == PRIO_PROCESS ? ESRCH : EINVAL;
        return -1;
    }
    return nice(0);
}

/* Set the nice value of this process. */
int
setpriority(int which, id_t who, int prio)
{
    int cur;
    if (which != PRIO_PROCESS || (who != 0 && who != (id_t)getpid())) {
        errno = which == PRIO_PROCESS ? ESRCH : EINVAL;
        return -1;
    }
    errno = 0;
    cur = nice(0);
    if (cur == -1 && errno)
        return -1;
    if (nice(prio - cur) == -1 && errno)
        return -1;
    return 0;
}

/* Get the names of the system. */
int
uname(struct utsname *u)
{
    /* The kernels give a value that is not negative on success. */
#if SVR4_IRIX
    return svr4_call3(SYS_irix_utssys, u, 0, 0) < 0 ? -1 : 0;
#else
    return svr4_call1(SYS_sol_uname, u) < 0 ? -1 : 0;
#endif
}

/* sysinfo(cmd, buf, size) of SVR4. */
static long
svr4_sysinfo(int cmd, char *buf, long size)
{
#if SVR4_IRIX
    return svr4_call3(SYS_irix_sysinfo, cmd, buf, size);
#else
    return svr4_call3(SYS_sol_sysinfo, cmd, buf, size);
#endif
}

/* Get the host name. */
int
gethostname(char *name, size_t len)
{
    char buf[257];
    if (svr4_sysinfo(SI_HOSTNAME, buf, sizeof(buf)) < 0)
        return -1;
    buf[sizeof(buf) - 1] = '\0';
    if (strlen(buf) >= len) {
        errno = ENAMETOOLONG;
        return -1;
    }
    strcpy(name, buf);
    return 0;
}

/* Return the host ID. */
long
gethostid(void)
{
    char          buf[64];
    unsigned long id = 0;
    char         *p;
    if (svr4_sysinfo(SI_HW_SERIAL, buf, sizeof(buf)) < 0)
        return 0;
    buf[sizeof(buf) - 1] = '\0';
    for (p = buf; *p >= '0' && *p <= '9'; p++)
        id = id * 10 + (unsigned long)(*p - '0');
    return (long)id;
}
