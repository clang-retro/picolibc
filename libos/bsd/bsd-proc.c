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
 * Processes, users and groups on FreeBSD, NetBSD and OpenBSD.
 */

#include "bsd-unix.h"
#include <grp.h>
#include <limits.h>
#include <sys/resource.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <ulimit.h>
#include <unistd.h>

/* The call numbers that are different on the three BSDs. */
#if defined(__FreeBSD__)
#define SYS_wait4     7
#define SYS_getsid    310
#define SYS_getrusage 117
#elif defined(__NetBSD__)
#define SYS_wait4     7 /* compat_50: a long time_t in the rusage */
#define SYS_getsid    286
#define SYS_getrusage 117
#else
#define SYS_wait4     (__obsd_era >= 2 ? 11 : 7)
#define SYS_getsid    255
#define SYS_getrusage (__obsd_era >= 2 ? 19 : 117)
#endif

/* The wait option WCONTINUED of the kernel. */
#if defined(__FreeBSD__)
#define K_WCONTINUED 4
#elif defined(__NetBSD__)
#define K_WCONTINUED 0x10
#else
#define K_WCONTINUED 8
#endif

/* Make a child process with the kernel call. Return 0 in the child. */
pid_t
__unix_fork(void)
{
    long child = 0;
    long pid = __bsd_call2(2, 0, &child);
    if (pid < 0)
        return -1;
    /* The second result is 1 in the child. New OpenBSD kernels do not
     * set the second result, and give 0 as the first result in the
     * child. */
    return (child || pid == 0) ? 0 : (pid_t)pid;
}

/* Replace the program of the process. */
int
execve(const char *path, char * const argv[], char * const envp[])
{
    return (int)bsd_call3(59, path, argv, envp);
}

/* Return the process ID of the parent. */
pid_t
getppid(void)
{
    return (pid_t)bsd_call0(39);
}

/* Return the real user ID. */
uid_t
getuid(void)
{
    return (uid_t)bsd_call0(24);
}

/* Return the effective user ID. */
uid_t
geteuid(void)
{
    return (uid_t)bsd_call0(25);
}

/* Return the real group ID. */
gid_t
getgid(void)
{
    return (gid_t)bsd_call0(47);
}

/* Return the effective group ID. */
gid_t
getegid(void)
{
    return (gid_t)bsd_call0(43);
}

/* Set the user IDs. */
int
setuid(uid_t uid)
{
    return (int)bsd_call1(23, uid);
}

/* Set the group IDs. */
int
setgid(gid_t gid)
{
    return (int)bsd_call1(181, gid);
}

/* Set the effective user ID. */
int
seteuid(uid_t uid)
{
    return (int)bsd_call1(183, uid);
}

/* Set the effective group ID. */
int
setegid(gid_t gid)
{
    return (int)bsd_call1(182, gid);
}

/* Set the real and effective user IDs. */
int
setreuid(uid_t ruid, uid_t euid)
{
    return (int)bsd_call2(126, (int)ruid, (int)euid);
}

/* Set the real and effective group IDs. */
int
setregid(gid_t rgid, gid_t egid)
{
    return (int)bsd_call2(127, (int)rgid, (int)egid);
}

/* Get the supplementary group IDs. */
int
getgroups(int n, gid_t list[])
{
    return (int)bsd_call2(79, n, list);
}

/* Set the supplementary group IDs. */
int
setgroups(int n, const gid_t *list)
{
    return (int)bsd_call2(80, n, list);
}

/* Return the process group ID. */
pid_t
getpgrp(void)
{
    return (pid_t)bsd_call0(81);
}

/* Make the process the leader of a new process group. */
pid_t
setpgrp(void)
{
    if (bsd_call2(82, 0, 0) < 0)
        return -1;
    return getpgrp();
}

/* Return the session ID of a process. */
pid_t
getsid(pid_t pid)
{
    return (pid_t)bsd_call1(SYS_getsid, pid);
}

/* Make a new session. */
pid_t
setsid(void)
{
    return (pid_t)bsd_call0(147);
}

/* Return the process group ID of a process. */
pid_t
getpgid(pid_t pid)
{
    return (pid_t)bsd_call1(207, pid);
}

/* Set the process group ID of a process. */
int
setpgid(pid_t pid, pid_t pgid)
{
    return (int)bsd_call2(82, pid, pgid);
}

/* Wait for a child process to change state. The wait status of the
 * kernel has the classic encoding, as picolibc's has. */
pid_t
waitpid(pid_t pid, int *status, int options)
{
    int  k = 0, st = 0;
    long r;
    if (options & WNOHANG)
        k |= 1;
    if (options & WUNTRACED)
        k |= 2;
    if (options & WCONTINUED)
        k |= K_WCONTINUED;
    r = bsd_call4(SYS_wait4, pid, &st, k, NULL);
    if (r < 0)
        return -1;
    if (status && r > 0)
        *status = st;
    return (pid_t)r;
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

/* The si_code values of SIGCHLD. */
#define K_CLD_EXITED    1
#define K_CLD_KILLED    2
#define K_CLD_DUMPED    3
#define K_CLD_STOPPED   5
#define K_CLD_CONTINUED 6

/* Wait for a child process, and get a siginfo_t. This uses wait4, thus
 * WNOWAIT is not available. */
int
waitid(idtype_t idtype, id_t id, siginfo_t *info, int options)
{
    pid_t pid;
    int   st = 0, wopt = 0;

    switch (idtype) {
    case P_PID:
        pid = (pid_t)id;
        break;
    case P_PGID:
        pid = -(pid_t)id;
        break;
    case P_ALL:
        pid = -1;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    if (options & WNOWAIT) {
        errno = EINVAL;
        return -1;
    }
    if (options & WNOHANG)
        wopt |= WNOHANG;
    if (options & WSTOPPED)
        wopt |= WUNTRACED;
    if (options & WCONTINUED)
        wopt |= WCONTINUED;
    pid = waitpid(pid, &st, wopt);
    if (pid < 0)
        return -1;
    memset(info, 0, sizeof(*info));
    if (pid == 0)
        return 0;
    info->si_signo = SIGCHLD;
    info->si_pid = pid;
    if (st == 0x13 || st == 0xffff) {
        /* WCONTINUED: 0x13 on FreeBSD, 0xffff on NetBSD and OpenBSD. */
        info->si_code = K_CLD_CONTINUED;
        info->si_status = SIGCONT;
    } else if (WIFEXITED(st)) {
        info->si_code = K_CLD_EXITED;
        info->si_status = WEXITSTATUS(st);
    } else if (WIFSTOPPED(st)) {
        info->si_code = K_CLD_STOPPED;
        info->si_status = WSTOPSIG(st);
    } else {
        info->si_code = (st & 0x80) ? K_CLD_DUMPED : K_CLD_KILLED;
        info->si_status = WTERMSIG(st);
    }
    return 0;
}

/* Make a pipe. */
int
pipe(int fds[2])
{
#if defined(__OpenBSD__)
    /* OpenBSD 2.6 and later: pipe(int *). */
    return (int)bsd_call1(263, fds);
#else
    long r, r1 = -1;
#if defined(__FreeBSD__)
    if (FB(1000000))
        return (int)bsd_call2(542, fds, 0); /* pipe2 */
#else
    if (NB(6, 0))
        return (int)bsd_call2(453, fds, 0); /* pipe2 */
#endif
    /* The old pipe gives the two descriptors as two results. */
    r = __bsd_call2(42, 0, &r1);
    if (r < 0)
        return -1;
    fds[0] = (int)r;
    fds[1] = (int)r1;
    return 0;
#endif
}

/* Duplicate a file descriptor. */
int
dup(int fd)
{
    return (int)bsd_call1(41, fd);
}

/* Get a scheduling priority. The result can be -1, thus clear errno to
 * see an error. */
int
getpriority(int which, id_t who)
{
    return (int)bsd_call2(100, which, who);
}

/* Set a scheduling priority. */
int
setpriority(int which, id_t who, int prio)
{
    return (int)bsd_call3(96, which, who, prio);
}

/* Change the nice value of the process. Return the new value. */
int
nice(int incr)
{
    int cur;
    errno = 0;
    cur = getpriority(PRIO_PROCESS, 0);
    if (cur == -1 && errno)
        return -1;
    if (setpriority(PRIO_PROCESS, 0, cur + incr) < 0) {
        if (errno == EACCES)
            errno = EPERM;
        return -1;
    }
    return getpriority(PRIO_PROCESS, 0);
}

/* The kernel struct rusage: two timevals, then 14 longs. */
struct bsd_rusage {
    union bsd_time utime;
    union bsd_time stime;
    long           other[14];
};

/* Get the resource use of the process or of its children. */
int
getrusage(int who, struct rusage *ru)
{
    struct bsd_rusage k;
    memset(&k, 0, sizeof(k));
    if (BSD_TIME64) {
        if (bsd_call2(SYS_getrusage, who, &k) < 0)
            return -1;
    } else {
        /* Two timevals of longs, then the 14 longs. */
        long w[4 + 14];
        if (bsd_call2(SYS_getrusage, who, w) < 0)
            return -1;
        bsd_time_put(&k.utime, w[0], w[1]);
        bsd_time_put(&k.stime, w[2], w[3]);
    }
    memset(ru, 0, sizeof(*ru));
    ru->ru_utime.tv_sec = (time_t)bsd_time_sec(&k.utime);
    ru->ru_utime.tv_usec = bsd_time_frac(&k.utime);
    ru->ru_stime.tv_sec = (time_t)bsd_time_sec(&k.stime);
    ru->ru_stime.tv_usec = bsd_time_frac(&k.stime);
    return 0;
}

/* The number of clock ticks in a second, for times. */
#define TICKS 100

/* Get the process times, from getrusage and the time of day. */
clock_t
times(struct tms *buf)
{
    struct rusage  self, child;
    struct timeval now;
    if (getrusage(RUSAGE_SELF, &self) < 0 || getrusage(RUSAGE_CHILDREN, &child) < 0)
        return (clock_t)-1;
#define T(tv) ((clock_t)((tv).tv_sec * TICKS + (tv).tv_usec / (1000000 / TICKS)))
    buf->tms_utime = T(self.ru_utime);
    buf->tms_stime = T(self.ru_stime);
    buf->tms_cutime = T(child.ru_utime);
    buf->tms_cstime = T(child.ru_stime);
    if (gettimeofday(&now, NULL) < 0)
        return (clock_t)-1;
    return T(now);
#undef T
}

/* Change a picolibc resource number to the kernel number. */
static int
rlimit_to_kernel(int resource)
{
    switch (resource) {
    case RLIMIT_NOFILE:
        return 8;
    case RLIMIT_AS:
#ifdef __OpenBSD__
        return 2; /* OpenBSD has no RLIMIT_AS: use the data size. */
#else
        return 10;
#endif
    default:
        return resource;
    }
}

/* Get a resource limit. The kernel rlim_t is 64 bits, with the same
 * RLIM_INFINITY. */
int
getrlimit(int resource, struct rlimit *rl)
{
    int64_t k[2];
    if (bsd_call2(194, rlimit_to_kernel(resource), k) < 0)
        return -1;
    rl->rlim_cur = (rlim_t)k[0];
    rl->rlim_max = (rlim_t)k[1];
    return 0;
}

/* Set a resource limit. */
int
setrlimit(int resource, const struct rlimit *rl)
{
    int64_t k[2];
    k[0] = (int64_t)rl->rlim_cur;
    k[1] = (int64_t)rl->rlim_max;
    return (int)bsd_call2(195, rlimit_to_kernel(resource), k);
}

/* Get or set the file size limit, in blocks of 512 bytes. */
long
ulimit(int cmd, ...)
{
    __builtin_va_list ap;
    long              arg;
    struct rlimit     rl;
    __builtin_va_start(ap, cmd);
    arg = __builtin_va_arg(ap, long);
    __builtin_va_end(ap);
    if (getrlimit(RLIMIT_FSIZE, &rl) < 0)
        return -1;
    switch (cmd) {
    case UL_GETFSIZE:
        return rl.rlim_cur == RLIM_INFINITY ? LONG_MAX : (long)(rl.rlim_cur / 512);
    case UL_SETFSIZE:
        rl.rlim_cur = (rlim_t)arg * 512;
        if (setrlimit(RLIMIT_FSIZE, &rl) < 0)
            return -1;
        return arg;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Get a string from sysctl into buf. */
static int
sysctl_str(int top, int name, char *buf, size_t size)
{
    int    mib[2] = { top, name };
    size_t len = size;
    if (__bsd_sysctl(mib, 2, buf, &len, NULL, 0) < 0)
        return -1;
    buf[size - 1] = '\0';
    if (len < size)
        buf[len] = '\0';
    return 0;
}

/* Get the names of the system. */
int
uname(struct utsname *u)
{
    memset(u, 0, sizeof(*u));
    if (sysctl_str(BSD_CTL_KERN, BSD_KERN_OSTYPE, u->sysname, sizeof(u->sysname)) < 0
        || sysctl_str(BSD_CTL_KERN, BSD_KERN_HOSTNAME, u->nodename, sizeof(u->nodename)) < 0
        || sysctl_str(BSD_CTL_KERN, BSD_KERN_OSRELEASE, u->release, sizeof(u->release)) < 0
        || sysctl_str(BSD_CTL_HW, BSD_HW_MACHINE, u->machine, sizeof(u->machine)) < 0)
        return -1;
    /* kern.version can be longer than the field, and has new lines. */
    if (sysctl_str(BSD_CTL_KERN, BSD_KERN_VERSION, u->version, sizeof(u->version)) == 0) {
        char *nl = strchr(u->version, '\n');
        if (nl)
            *nl = '\0';
    }
    return 0;
}

/* Get the host name. */
int
gethostname(char *name, size_t len)
{
    char buf[256];
    if (sysctl_str(BSD_CTL_KERN, BSD_KERN_HOSTNAME, buf, sizeof(buf)) < 0)
        return -1;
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
    int    mib[2] = { BSD_CTL_KERN, BSD_KERN_HOSTID };
    long   id = 0;
    size_t len = sizeof(id);
    if (__bsd_sysctl(mib, 2, &id, &len, NULL, 0) < 0)
        return 0;
    if (len == sizeof(int)) {
        int i;
        memcpy(&i, &id, sizeof(i));
        return i;
    }
    return id;
}
