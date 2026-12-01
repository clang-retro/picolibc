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
 * Starting programs: the spawn functions of <process.h>, with INT 21h
 * function 4Bh. DOS runs one program at a time, so P_WAIT runs the child
 * and returns its exit code (INT 21h function 4Dh), P_OVERLAY runs it and
 * then exits with that code (this is how exec works here), and P_NOWAIT
 * gives EINVAL. Before the child runs, the program gives the memory that
 * its heap does not use back to DOS. The child gets the arguments as a
 * command tail, quoted as start.c splits them: a space separates them,
 * double quotes group them, and \" is a quote. 16-bit Windows cannot do
 * this, and gives ENOSYS.
 */

#include "local-msdos.h"
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern char **environ;

#ifndef __WINDOWS__
/* Return the segment of the data at P, as a far pointer has it. */
static uint16_t
segment_of(const void *p)
{
    uint16_t seg = __MSDOS_SEG(p);
    (void)p;
#ifndef __DPMI__
    if (!seg)
        __asm__("movw %%ds, %0" : "=r"(seg));
#endif
    return seg;
}
#endif

/* Return nonzero when file NAME exists and is not a directory. */
static int
is_file(const char *name)
{
    struct __msdos_regs r = { .ax = 0x4300, .dx = __MSDOS_OFF(name), .ds = __MSDOS_SEG(name) };
    return !__msdos_int21(&r) && !(r.cx & 0x18);
}

/* Put DIR (DLEN bytes), a backslash if needed, NAME and EXT in BUF.
 * Return nonzero when that file exists. */
static int
try_file(char *buf, size_t size, const char *dir, size_t dlen, const char *name, const char *ext)
{
    size_t nlen = strlen(name), elen = strlen(ext);
    if (dlen + nlen + elen + 2 > size)
        return 0;
    memcpy(buf, dir, dlen);
    if (dlen && dir[dlen - 1] != '\\' && dir[dlen - 1] != '/' && dir[dlen - 1] != ':')
        buf[dlen++] = '\\';
    memcpy(buf + dlen, name, nlen);
    memcpy(buf + dlen + nlen, ext, elen + 1);
    return is_file(buf);
}

/* Try NAME in directory DIR: as it is when it has an extension, else
 * with .COM and then .EXE. */
static int
try_dir(char *buf, size_t size, const char *dir, size_t dlen, const char *name, int has_ext)
{
    if (has_ext)
        return try_file(buf, size, dir, dlen, name, "");
    return try_file(buf, size, dir, dlen, name, ".COM")
        || try_file(buf, size, dir, dlen, name, ".EXE");
}

/* Find the file of program NAME. See local-msdos.h. */
int
__msdos_find_program(char *buf, size_t size, const char *name, int search)
{
    const char *base = name;
    for (const char *s = name; *s; s++)
        if (*s == '/' || *s == '\\' || *s == ':')
            base = s + 1;
    int has_ext = strchr(base, '.') != NULL;
    if (try_dir(buf, size, "", 0, name, has_ext))
        return 0;
    if (search && base == name) {
        const char *p = getenv("PATH");
        while (p && *p) {
            const char *end = strchr(p, ';');
            size_t      n = end ? (size_t)(end - p) : strlen(p);
            if (n && try_dir(buf, size, p, n, name, has_ext))
                return 0;
            p = end ? end + 1 : NULL;
        }
    }
    errno = ENOENT;
    return -1;
}

/* Make the command tail of ARGV in TAIL (128 bytes). Return 0, or -1
 * with E2BIG when the arguments do not fit in 126 bytes. */
static int
make_tail(char *tail, char * const argv[])
{
    char *d = tail + 1, *end = tail + 127;
    for (size_t i = 1; argv && argv[0] && argv[i]; i++) {
        const char *s = argv[i];
        int         quote = !*s || strpbrk(s, " \t\"") != NULL;
        if (d >= end)
            goto too_big;
        *d++ = ' ';
        if (quote) {
            if (d >= end)
                goto too_big;
            *d++ = '"';
        }
        for (; *s; s++) {
            if (*s == '"') {
                if (d >= end)
                    goto too_big;
                *d++ = '\\';
            }
            if (d >= end)
                goto too_big;
            *d++ = *s;
        }
        if (quote) {
            if (d >= end)
                goto too_big;
            *d++ = '"';
        }
    }
    tail[0] = (char)(d - tail - 1);
    *d = '\r';
    return 0;
too_big:
    errno = E2BIG;
    return -1;
}

#ifndef __WINDOWS__
/* Make the environment block of ENVP in DOS memory: the strings, an
 * empty string, a count of 1 and the program PATH (DOS 3 and later).
 * Return its segment, or 0 with errno set. */
static uint16_t
make_env(char * const envp[], const char *path)
{
    uint32_t size = 1 + 2 + strlen(path) + 1;
    for (size_t i = 0; envp && envp[i]; i++)
        size += strlen(envp[i]) + 1;
    if (size > 0x7fff) {
        errno = E2BIG;
        return 0;
    }
    uint16_t seg = __msdos_alloc_paras((uint16_t)((size + 15) >> 4));
    if (!seg) {
        errno = ENOMEM;
        return 0;
    }
    char __far *d = (char __far *)((uint32_t)seg << 16);
    for (size_t i = 0; envp && envp[i]; i++) {
        size_t n = strlen(envp[i]) + 1;
        _fmemcpy(d, envp[i], n);
        d += n;
    }
    *d++ = '\0';
    *d++ = 1;
    *d++ = 0;
    _fmemcpy(d, path, strlen(path) + 1);
    return seg;
}
#endif

/* Run program PATH. See local-msdos.h. */
int
__msdos_exec(int mode, const char *path, const char *tail, char * const envp[])
{
    if (mode != P_WAIT && mode != P_OVERLAY) {
        errno = EINVAL;
        return -1;
    }
#ifdef __WINDOWS__
    (void)path;
    (void)tail;
    (void)envp;
    errno = ENOSYS;
    return -1;
#else
    /* A blank file control block for the two FCBs of the child's PSP. */
    static const char fcb[16] = { 0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ' };
    struct {
        uint16_t env, tail_off, tail_seg, fcb1_off, fcb1_seg, fcb2_off, fcb2_seg;
    } pb;
    uint16_t env = make_env(envp ? envp : environ, path);
    if (!env)
        return -1;
    /* What the program wrote comes before what the child writes. */
    fflush(stdout);
    fflush(stderr);
    __msdos_release_memory();
    pb.env = env;
    pb.tail_off = __MSDOS_OFF(tail);
    pb.tail_seg = segment_of(tail);
    pb.fcb1_off = pb.fcb2_off = __MSDOS_OFF(fcb);
    pb.fcb1_seg = pb.fcb2_seg = segment_of(fcb);
    struct __msdos_regs r = { .ax = 0x4b00,
                              .dx = __MSDOS_OFF(path),
                              .ds = __MSDOS_SEG(path),
                              .bx = __MSDOS_OFF(&pb),
                              .es = __MSDOS_SEG(&pb) };
    int                 err = __msdos_int21(&r);
    uint16_t            code = r.ax;
    struct __msdos_regs f = { .ax = 0x4900, .es = env };
    __msdos_int21(&f);
    if (err)
        return __msdos_error(code);
    r = (struct __msdos_regs) { .ax = 0x4d00 };
    __msdos_int21(&r);
    int status = r.ax & 0xff;
    if (mode == P_OVERLAY)
        _exit(status);
    return status;
#endif
}

/* Find program NAME (in the PATH too with SEARCH) and run it with ARGV
 * and ENVP. */
static int
spawn(int mode, const char *name, char * const argv[], char * const envp[], int search)
{
    char path[128], tail[128];
    if (mode != P_WAIT && mode != P_OVERLAY) {
        errno = EINVAL;
        return -1;
    }
    if (make_tail(tail, argv) < 0 || __msdos_find_program(path, sizeof(path), name, search) < 0)
        return -1;
    return __msdos_exec(mode, path, tail, envp);
}

/* Run program PATH with the arguments ARGV. */
int
spawnv(int mode, const char *path, char * const argv[])
{
    return spawn(mode, path, argv, NULL, 0);
}

/* Run program PATH with the arguments ARGV and the environment ENVP. */
int
spawnve(int mode, const char *path, char * const argv[], char * const envp[])
{
    return spawn(mode, path, argv, envp, 0);
}

/* Run program FILE, from the PATH too, with the arguments ARGV. */
int
spawnvp(int mode, const char *file, char * const argv[])
{
    return spawn(mode, file, argv, NULL, 1);
}

/* Run program FILE, from the PATH too, with ARGV and ENVP. */
int
spawnvpe(int mode, const char *file, char * const argv[], char * const envp[])
{
    return spawn(mode, file, argv, envp, 1);
}

/* The spawnl forms: collect the arguments up to a NULL and, with ENV,
 * the environment after it, and call spawn. */
static int
spawnl_(int mode, const char *name, const char *arg0, va_list ap, int env, int search)
{
    va_list count;
    size_t  n = 1;
    va_copy(count, ap);
    while (va_arg(count, char *))
        n++;
    va_end(count);
    char **argv = malloc((n + 1) * sizeof(char *));
    if (!argv) {
        errno = ENOMEM;
        return -1;
    }
    argv[0] = (char *)arg0;
    for (size_t i = 1; i <= n; i++)
        argv[i] = va_arg(ap, char *);
    char * const *envp = env ? va_arg(ap, char * const *) : NULL;
    int           r = spawn(mode, name, argv, envp, search);
    free(argv);
    return r;
}

/* Run program PATH with the arguments that follow ARG0. */
int
spawnl(int mode, const char *path, const char *arg0, ...)
{
    va_list ap;
    va_start(ap, arg0);
    int r = spawnl_(mode, path, arg0, ap, 0, 0);
    va_end(ap);
    return r;
}

/* As spawnl, with the environment after the NULL. */
int
spawnle(int mode, const char *path, const char *arg0, ...)
{
    va_list ap;
    va_start(ap, arg0);
    int r = spawnl_(mode, path, arg0, ap, 1, 0);
    va_end(ap);
    return r;
}

/* As spawnl, from the PATH too. */
int
spawnlp(int mode, const char *file, const char *arg0, ...)
{
    va_list ap;
    va_start(ap, arg0);
    int r = spawnl_(mode, file, arg0, ap, 0, 1);
    va_end(ap);
    return r;
}

/* As spawnle, from the PATH too. */
int
spawnlpe(int mode, const char *file, const char *arg0, ...)
{
    va_list ap;
    va_start(ap, arg0);
    int r = spawnl_(mode, file, arg0, ap, 1, 1);
    va_end(ap);
    return r;
}
