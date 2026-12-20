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
#include <dlfcn.h>
#include <pwd.h>
#include <search.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wchar.h>

/*
 * The XSI library calls that use no system call of their own: terminal
 * names, temporary names, queues, configuration strings, the random
 * state and the dynamic loading stubs. The DOS layer also uses this file.
 */

/* The path of the controlling terminal. DOS names the console CON. */
#ifdef __MSDOS__
#define UNIX_CTERMID "CON"
#else
#define UNIX_CTERMID "/dev/tty"
#endif

int ttyslot(void);

/* Return the index of the terminal of this process in the utmp file.
 * This library does not read utmp, so there is no index. */
int
ttyslot(void)
{
    return -1;
}

/* Return the path of the controlling terminal. */
char *
ctermid(char *s)
{
    static char buf[L_ctermid];
    if (!s)
        s = buf;
    strcpy(s, UNIX_CTERMID);
    return s;
}

/* Return the login name of the effective user. */
char *cuserid(char *s);

/* Get the login name of the user of the process. */
char *
cuserid(char *s)
{
    static char    buf[L_cuserid];
    struct passwd *pw = getpwuid(geteuid());
    if (!s)
        s = buf;
    if (!pw) {
        s[0] = '\0';
        return s == buf ? NULL : s;
    }
    strncpy(s, pw->pw_name, L_cuserid - 1);
    s[L_cuserid - 1] = '\0';
    return s;
}

/* Let the user of a pseudo-terminal open the subsidiary device. The
 * devices of these systems are ready for use, so there is nothing to do. */
int
grantpt(int fd)
{
    if (!isatty(fd))
        return -1;
    return 0;
}

/* Make a name for a temporary file in dir (or TMPDIR, P_tmpdir or /tmp),
 * that starts with pfx. The caller frees the name. */
char *
tempnam(const char *dir, const char *pfx)
{
    static unsigned count;
    const char     *env = getenv("TMPDIR");
    const char     *dirs[4];
    size_t          i;

    dirs[0] = env;
    dirs[1] = dir;
    dirs[2] = P_tmpdir;
    dirs[3] = "/tmp";
    if (!pfx)
        pfx = "tmp";
    for (i = 0; i < 4; i++) {
        size_t      len;
        char       *name;
        struct stat st;
        int         tries;

        if (!dirs[i] || stat(dirs[i], &st) < 0 || !S_ISDIR(st.st_mode) || access(dirs[i], W_OK) < 0)
            continue;
        len = strlen(dirs[i]) + 1 + 5 + 24;
        name = malloc(len);
        if (!name)
            return NULL;
        for (tries = 0; tries < 1000; tries++) {
            snprintf(name, len, "%s/%.5s%ld.%u", dirs[i], pfx, (long)getpid(), count++);
            if (access(name, F_OK) < 0)
                return name;
        }
        free(name);
    }
    errno = ENOENT;
    return NULL;
}

/* Read an int from f. */
int
getw(FILE *f)
{
    int w;
    if (fread(&w, sizeof(w), 1, f) != 1)
        return EOF;
    return w;
}

/* Write the int w to f. */
int
putw(int w, FILE *f)
{
    return fwrite(&w, sizeof(w), 1, f) == 1 ? 0 : EOF;
}

void insque(void *elem, void *pred);
void remque(void *elem);
int  ttyslot(void);

/* An element of a queue for insque and remque. */
struct qelem {
    struct qelem *q_forw;
    struct qelem *q_back;
};

/* Put elem in a queue after pred. */
void
insque(void *elem, void *pred)
{
    struct qelem *e = elem, *p = pred;
    if (!p) {
        e->q_forw = e->q_back = NULL;
        return;
    }
    e->q_forw = p->q_forw;
    e->q_back = p;
    if (p->q_forw)
        p->q_forw->q_back = e;
    p->q_forw = e;
}

/* Take elem out of its queue. */
void
remque(void *elem)
{
    struct qelem *e = elem;
    if (e->q_forw)
        e->q_forw->q_back = e->q_back;
    if (e->q_back)
        e->q_back->q_forw = e->q_forw;
}

/* The old XSI name of wcsstr. */
wchar_t *wcswcs(const wchar_t *s, const wchar_t *find);

/* Find a wide string in a different wide string (old name of wcsstr). */
wchar_t *
wcswcs(const wchar_t *s, const wchar_t *find)
{
    return (wchar_t *)wcsstr(s, find);
}

/* Return the value of a configuration string. */
size_t
confstr(int name, char *buf, size_t len)
{
    const char *v;
    size_t      n;
    switch (name) {
    case _CS_PATH:
        v = "/bin:/usr/bin";
        break;
    default:
        errno = EINVAL;
        return 0;
    }
    n = strlen(v) + 1;
    if (buf && len) {
        strncpy(buf, v, len - 1);
        buf[len - 1] = '\0';
    }
    return n;
}

/*
 * initstate and setstate. random() keeps its state in one 64-bit value;
 * the state buffer of the caller holds a copy of it while the buffer is
 * not in use.
 */

extern __THREAD_LOCAL uint64_t _rand_next;

static char                   *cur_state;
static uint64_t                default_state[1];

/* Save the state of random() in the current state buffer. */
static char *
save_state(void)
{
    char *old = cur_state ? cur_state : (char *)default_state;
    memcpy(old, &_rand_next, sizeof(_rand_next));
    return old;
}

/* Start random() again from seed, with state as its state buffer. */
char *
initstate(unsigned seed, char *state, size_t n)
{
    char *old;
    if (n < 8) {
        errno = EINVAL;
        return NULL;
    }
    old = save_state();
    cur_state = state;
    srandom(seed);
    memcpy(state, &_rand_next, sizeof(_rand_next));
    return old;
}

/* Use state, from initstate, as the state of random(). */
char *
setstate(char *state)
{
    char *old = save_state();
    cur_state = state;
    memcpy(&_rand_next, state, sizeof(_rand_next));
    return old;
}

/*
 * Dynamic loading. The programs are static, so there are no libraries to
 * load.
 */

static const char *dl_error;

/* Open a library: not possible. */
void *
dlopen(const char *file, int mode)
{
    (void)file;
    (void)mode;
    dl_error = "dynamic loading is not supported";
    return NULL;
}

/* Find a symbol: not possible. */
void *
dlsym(void * restrict handle, const char * restrict name)
{
    (void)handle;
    (void)name;
    dl_error = "dynamic loading is not supported";
    return NULL;
}

/* Close a library: there are none. */
int
dlclose(void *handle)
{
    (void)handle;
    dl_error = "dynamic loading is not supported";
    return -1;
}

/* Return the last error, and clear it. */
char *
dlerror(void)
{
    const char *e = dl_error;
    dl_error = NULL;
    return (char *)e;
}
