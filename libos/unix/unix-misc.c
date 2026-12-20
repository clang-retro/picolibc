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
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pwd.h>
#include <search.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <wchar.h>

/*
 * Process, file and library calls that all the UNIX layers share. They
 * use the system calls of the OS layer.
 */

/* Make a child process. Run the pthread_atfork handlers before and
 * after. */
pid_t
fork(void)
{
    pid_t pid;
    __pt_fork_prepare();
    pid = __unix_fork();
    if (pid == 0)
        __pt_fork_child();
    else
        __pt_fork_parent();
    return pid;
}

/* Run path with the arguments that follow, up to a NULL, and the
 * environment that comes after the NULL. */
int
execle(const char *path, const char *arg0, ...)
{
    va_list       ap;
    size_t        n = 1, i;
    char * const *envp;
    const char  **argv;

    va_start(ap, arg0);
    while (va_arg(ap, const char *))
        n++;
    va_end(ap);
    argv = malloc((n + 1) * sizeof(char *));
    if (!argv)
        return -1;
    va_start(ap, arg0);
    argv[0] = arg0;
    for (i = 1; i <= n; i++)
        argv[i] = i < n ? va_arg(ap, const char *) : NULL;
    if (n > 0)
        (void)va_arg(ap, const char *);
    envp = va_arg(ap, char * const *);
    va_end(ap);
    execve(path, (char * const *)argv, envp);
    free(argv);
    return -1;
}

/* vfork is fork: the child gets a copy of the memory. */
pid_t
vfork(void)
{
    return fork();
}

/* Add fd to the poll array p if it is in one of the three sets. */
static void
select_add(struct pollfd *p, nfds_t *n, int fd, fd_set *r, fd_set *w, fd_set *e)
{
    short ev = 0;
    if (r && FD_ISSET(fd, r))
        ev |= POLLIN;
    if (w && FD_ISSET(fd, w))
        ev |= POLLOUT;
    if (e && FD_ISSET(fd, e))
        ev |= POLLPRI;
    if (ev) {
        p[*n].fd = fd;
        p[*n].events = ev;
        p[*n].revents = 0;
        (*n)++;
    }
}

/* select, with poll. */
int
select(int nfds, fd_set * restrict r, fd_set * restrict w, fd_set * restrict e,
       struct timeval * restrict tv)
{
    struct pollfd p[FD_SETSIZE];
    nfds_t        n = 0, i;
    int           fd, timeout = -1, count = 0, ret;

    if (nfds < 0 || nfds > FD_SETSIZE) {
        errno = EINVAL;
        return -1;
    }
    for (fd = 0; fd < nfds; fd++)
        select_add(p, &n, fd, r, w, e);
    if (tv) {
        long long ms = (long long)tv->tv_sec * 1000 + (tv->tv_usec + 999) / 1000;
        timeout = ms > INT_MAX ? INT_MAX : (int)ms;
    }
    ret = poll(p, n, timeout);
    if (ret < 0)
        return -1;
    for (i = 0; i < n; i++) {
        fd = p[i].fd;
        if (p[i].revents & POLLNVAL) {
            errno = EBADF;
            return -1;
        }
    }
    if (r)
        FD_ZERO(r);
    if (w)
        FD_ZERO(w);
    if (e)
        FD_ZERO(e);
    for (i = 0; i < n; i++) {
        short re = p[i].revents;
        fd = p[i].fd;
        if (r && (p[i].events & POLLIN) && (re & (POLLIN | POLLHUP | POLLERR))) {
            FD_SET(fd, r);
            count++;
        }
        if (w && (p[i].events & POLLOUT) && (re & (POLLOUT | POLLERR))) {
            FD_SET(fd, w);
            count++;
        }
        if (e && (p[i].events & POLLPRI) && (re & POLLPRI)) {
            FD_SET(fd, e);
            count++;
        }
    }
    return count;
}

/* Lock, test or unlock a section of a file with fcntl locks. */
int
lockf(int fd, int cmd, off_t len)
{
    struct flock fl;
    memset(&fl, 0, sizeof(fl));
    fl.l_whence = SEEK_CUR;
    fl.l_start = 0;
    fl.l_len = (long)len;
    switch (cmd) {
    case F_ULOCK:
        fl.l_type = F_UNLCK;
        return fcntl(fd, F_SETLK, &fl);
    case F_LOCK:
        fl.l_type = F_WRLCK;
        return fcntl(fd, F_SETLKW, &fl);
    case F_TLOCK:
        fl.l_type = F_WRLCK;
        return fcntl(fd, F_SETLK, &fl);
    case F_TEST:
        fl.l_type = F_WRLCK;
        if (fcntl(fd, F_GETLK, &fl) < 0)
            return -1;
        if (fl.l_type == F_UNLCK || fl.l_pid == getpid())
            return 0;
        errno = EACCES;
        return -1;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Return the maximum number of open files. */
int
getdtablesize(void)
{
    struct rlimit rl;
    if (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur != RLIM_INFINITY && rl.rlim_cur < INT_MAX)
        return (int)rl.rlim_cur;
    return OPEN_MAX;
}

/* Set the end of the heap to addr. */
int
brk(void *addr)
{
    char *cur = sbrk(0);
    if (cur == (char *)-1)
        return -1;
    return sbrk((char *)addr - cur) == (void *)-1 ? -1 : 0;
}

/* Look in the directory dir for the device that has the device number of
 * st. Put its path in buf. */
static int
find_tty(const char *dir, const struct stat *st, char *buf, size_t size)
{
    DIR           *d = opendir(dir);
    struct dirent *e;
    struct stat    s;
    char           path[PATH_MAX];
    int            r = ENOTTY;

    if (!d)
        return ENOTTY;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.')
            continue;
        if (strlen(dir) + 1 + strlen(e->d_name) >= sizeof(path))
            continue;
        strcpy(path, dir);
        strcat(path, "/");
        strcat(path, e->d_name);
        if (stat(path, &s) < 0 || !S_ISCHR(s.st_mode) || s.st_rdev != st->st_rdev)
            continue;
        if (strlen(path) >= size) {
            r = ERANGE;
            break;
        }
        strcpy(buf, path);
        r = 0;
        break;
    }
    closedir(d);
    return r;
}

/* Put the path of the terminal open on fd in buf. */
int
ttyname_r(int fd, char *buf, size_t size)
{
    static const char * const dirs[] = { "/dev/pts", "/dev/term", "/dev" };
    struct stat               st;
    size_t                    i;

    if (!isatty(fd))
        return errno ? errno : ENOTTY;
    if (fstat(fd, &st) < 0)
        return errno;
    for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++) {
        int r = find_tty(dirs[i], &st, buf, size);
        if (r != ENOTTY)
            return r;
    }
    return ENOTTY;
}

/* Return the path of the terminal open on fd, in a static buffer. */
char *
ttyname(int fd)
{
    static char buf[PATH_MAX];
    int         r = ttyname_r(fd, buf, sizeof(buf));
    if (r) {
        errno = r;
        return NULL;
    }
    return buf;
}

/* Find the absolute path of path, with no ".", ".." or symbolic links,
 * and put it in resolved (PATH_MAX bytes) or in a malloc buffer. */
char *
realpath(const char * restrict path, char * restrict resolved)
{
    char   out[PATH_MAX], rest[PATH_MAX], link[PATH_MAX];
    size_t olen;
    int    links = 0;

    if (!path) {
        errno = EINVAL;
        return NULL;
    }
    if (!*path) {
        errno = ENOENT;
        return NULL;
    }
    if (strlen(path) >= sizeof(rest)) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    strcpy(rest, path);
    if (rest[0] == '/') {
        out[0] = '\0';
    } else if (!getcwd(out, sizeof(out))) {
        return NULL;
    } else if (!strcmp(out, "/")) {
        out[0] = '\0';
    }
    olen = strlen(out);

    while (rest[0]) {
        char       *p = rest, *slash;
        size_t      n;
        struct stat st;
        ssize_t     l;

        while (*p == '/')
            p++;
        slash = strchr(p, '/');
        n = slash ? (size_t)(slash - p) : strlen(p);
        if (n == 0) {
            rest[0] = '\0';
            break;
        }
        if (n == 1 && p[0] == '.') {
            memmove(rest, p + n, strlen(p + n) + 1);
            continue;
        }
        if (n == 2 && p[0] == '.' && p[1] == '.') {
            while (olen > 0 && out[olen - 1] != '/')
                olen--;
            if (olen > 0)
                olen--;
            out[olen] = '\0';
            memmove(rest, p + n, strlen(p + n) + 1);
            continue;
        }
        if (olen + 1 + n >= sizeof(out)) {
            errno = ENAMETOOLONG;
            return NULL;
        }
        out[olen] = '/';
        memcpy(out + olen + 1, p, n);
        out[olen + 1 + n] = '\0';
        memmove(rest, p + n, strlen(p + n) + 1);
        if (lstat(out, &st) < 0)
            return NULL;
        if (S_ISLNK(st.st_mode)) {
            if (++links > 32) {
                errno = ELOOP;
                return NULL;
            }
            l = readlink(out, link, sizeof(link) - 1);
            if (l < 0)
                return NULL;
            link[l] = '\0';
            if ((size_t)l + strlen(rest) + 2 >= sizeof(rest)) {
                errno = ENAMETOOLONG;
                return NULL;
            }
            /* Put the link text in front of the rest of the path. */
            memmove(rest + l + 1, rest, strlen(rest) + 1);
            memcpy(rest, link, (size_t)l);
            rest[l] = '/';
            if (link[0] == '/')
                olen = 0;
            out[olen] = '\0';
            continue;
        }
        olen += 1 + n;
        if (slash && !S_ISDIR(st.st_mode)) {
            errno = ENOTDIR;
            return NULL;
        }
    }
    if (olen == 0) {
        out[0] = '/';
        out[1] = '\0';
    }
    if (!resolved) {
        resolved = malloc(strlen(out) + 1);
        if (!resolved)
            return NULL;
    }
    strcpy(resolved, out);
    return resolved;
}
