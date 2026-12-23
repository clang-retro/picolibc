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
 * function 4Bh. P_WAIT runs the child and returns its exit code (INT 21h
 * function 4Dh), and P_OVERLAY runs it and then exits with that code
 * (this is how exec works here). P_NOWAIT needs the process kernel of
 * dos-sdk (KERNEL.COM): the program forks, and the child runs the program
 * with P_OVERLAY; the parent gets the process ID of the child. Without
 * the kernel, DOS runs one program at a time, and P_NOWAIT gives EINVAL.
 * In a kernel session, the program runs in the memory of the process, and
 * the other processes continue while it runs. Before the child runs, the program gives the memory
 * that its heap does not use back to DOS. The child gets the arguments as a command tail, quoted as
 * start.c splits them: a space separates them, double quotes group them, and \" is a quote. 16-bit
 * Windows cannot do this, and gives ENOSYS.
 *
 * On 32-bit DOS (DOS/32A), DOS runs the child in real mode. The path,
 * the command tail and the parameter block go to the transfer buffer
 * in DOS memory, the environment goes to a block of DOS memory, and
 * the program calls INT 21h function 4Bh through DPMI.
 */

#include "local-msdos.h"
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __DPMI__
#include <dpmi.h>
#include <fcntl.h>
#endif

extern char **environ;

#if !defined(__WINDOWS__) && !defined(__DPMI__)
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
int
__msdos_make_tail(char *tail, char * const argv[])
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

#if !defined(__WINDOWS__) && !defined(__DPMI__)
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

#ifdef __DPMI__
/* A blank file control block for the two FCBs of the child's PSP. */
static const char blank_fcb[16] = { 0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ' };

/* The places in the transfer buffer: the FCB, the parameter block, the
 * command tail (128 bytes) and the path. */
#define TB_FCB  0
#define TB_PB   16
#define TB_TAIL 48
#define TB_PATH 176

/* Run program PATH with the command tail TAIL and the environment ENVP,
 * through DPMI (see the top of this file). MODE is P_WAIT or
 * P_OVERLAY. */
static int
dpmi_exec(int mode, const char *path, const char *tail, char * const envp[])
{
    size_t plen = strlen(path) + 1;
    if (plen > __DPMI_TB_SIZE - TB_PATH || __dpmi_tb_alloc() < 0) {
        errno = ENOMEM;
        return -1;
    }

    /* The environment block: the strings, an empty string, a count of
     * 1 and the program path. */
    uint32_t size = 1 + 2 + plen;
    for (size_t i = 0; envp && envp[i]; i++)
        size += strlen(envp[i]) + 1;
    if (size > 0x7fff) {
        errno = E2BIG;
        return -1;
    }
    int sel, seg = __dpmi_allocate_dos_memory((int)((size + 15) >> 4), &sel);
    if (seg < 0) {
        errno = ENOMEM;
        return -1;
    }
    char *d = (char *)((uintptr_t)seg << 4);
    for (size_t i = 0; envp && envp[i]; i++) {
        size_t n = strlen(envp[i]) + 1;
        memcpy(d, envp[i], n);
        d += n;
    }
    *d++ = '\0';
    *d++ = 1;
    *d++ = 0;
    memcpy(d, path, plen);

    /* What the program wrote comes before what the child writes. */
    fflush(stdout);
    fflush(stderr);

    char    *tb = __dpmi_tb;
    uint16_t tbseg = __dpmi_tb_seg;
    uint16_t pb[7] = { (uint16_t)seg, TB_TAIL, tbseg, TB_FCB, tbseg, TB_FCB, tbseg };
    memcpy(tb + TB_FCB, blank_fcb, sizeof(blank_fcb));
    memcpy(tb + TB_PB, pb, sizeof(pb));
    memcpy(tb + TB_TAIL, tail, 128);
    memcpy(tb + TB_PATH, path, plen);

    __dpmi_regs rm;
    memset(&rm, 0, sizeof(rm));
    rm.x.ax = 0x4b00;
    rm.x.ds = rm.x.es = tbseg;
    rm.x.dx = TB_PATH;
    rm.x.bx = TB_PB;
    /* DOS sets the real-mode vector of INT 22h (the terminate address)
     * for the child. Put it back after, else DOS/32A warns at exit. */
    __dpmi_paddr int22;
    int          saved = __dpmi_get_real_mode_interrupt_vector(0x22, &int22) == 0;
    int          err = __dpmi_int(0x21, &rm) < 0;
    if (saved)
        __dpmi_set_real_mode_interrupt_vector(0x22, &int22);
    uint16_t code = err ? 0x01 : rm.x.ax; /* invalid function */
    err |= rm.x.flags & 1;
    __dpmi_free_dos_memory(sel);
    if (err)
        return __msdos_error(code);

    struct __msdos_regs r = { .ax = 0x4d00 };
    __msdos_int21(&r);
    int status = r.ax & 0xff;
    if (mode == P_OVERLAY)
        _exit(status);
    return status;
}
#endif

#if defined(__MSDOS_KERNEL) && !defined(__DPMI__)
/* Tell the kernel that this process runs a program in place of itself
 * (ON 1), or that the program did not start (ON 0): KERNEL_EXEC. */
static void
set_exec(int on)
{
    uint16_t bx = (uint16_t)on, cx = 0, dx = 0;
    __msdos_kernel_call(__MSDOS_KEXEC, &bx, &cx, &dx);
}
#endif

#if defined(__DPMI__) && defined(__MSDOS_KERNEL)
/*
 * In a session of the kernel of 32-bit DOS, a program that a process runs
 * runs in real mode, and the kernel does not serve its pipe calls. Thus
 * a standard handle that is a pipe end goes through a temporary file:
 * the process reads a read end to its end into the file before the
 * program runs, and writes the file of a write end to the pipe after.
 */
struct bridge {
    int  saved; /* a copy of the pipe end, or -1 when not a pipe end */
    int  end;   /* 0 for a read end, 1 for a write end */
    char name[16];
};

/* Puts a temporary file in place of each standard handle that is a pipe
 * end. Returns 0, or -1 with errno set. */
static int
bridge_start(struct bridge b[3])
{
    static char buf[512];
    for (int fd = 0; fd < 3; fd++) {
        b[fd].saved = -1;
        int end = __msdos_k32_pipe_end(fd);
        if (end < 0)
            continue;
        snprintf(b[fd].name, sizeof(b[fd].name), "K32P%04X.%03d", (unsigned)getpid() & 0xffff, fd);
        int t = open(b[fd].name, O_RDWR | O_CREAT | O_TRUNC | O_BINARY, 0600);
        if (t < 0)
            return -1;
        b[fd].end = end;
        b[fd].saved = dup(fd);
        if (end == 0) {
            ssize_t n;
            while ((n = read(fd, buf, sizeof(buf))) > 0)
                write(t, buf, (size_t)n);
            lseek(t, 0, SEEK_SET);
        }
        dup2(t, fd);
        close(t);
    }
    return 0;
}

/* Puts the pipe ends back, after the program ended: writes the file of a
 * write end to the pipe. */
static void
bridge_end(struct bridge b[3])
{
    static char buf[512];
    for (int fd = 0; fd < 3; fd++) {
        if (b[fd].saved < 0)
            continue;
        if (b[fd].end == 1) {
            ssize_t n;
            lseek(fd, 0, SEEK_SET);
            while ((n = read(fd, buf, sizeof(buf))) > 0)
                write(b[fd].saved, buf, (size_t)n);
        }
        dup2(b[fd].saved, fd);
        close(b[fd].saved);
        unlink(b[fd].name);
    }
}
#endif

/* Run program PATH. See local-msdos.h. */
int
__msdos_exec(int mode, const char *path, const char *tail, char * const envp[])
{
#ifdef __MSDOS_KERNEL
    if (mode == P_NOWAIT && __msdos_kernel_session()) {
        fflush(stdout);
        fflush(stderr);
        pid_t pid = fork();
        if (pid == 0) {
            __msdos_exec(P_OVERLAY, path, tail, envp);
            _exit(127);
        }
        return pid;
    }
#endif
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
#elif defined(__DPMI__)
#ifdef __MSDOS_KERNEL
    if (__msdos_ksession) {
        struct bridge b[3];
        int r = bridge_start(b) < 0 ? -1 : dpmi_exec(P_WAIT, path, tail, envp ? envp : environ);
        bridge_end(b);
        if (mode == P_OVERLAY && r >= 0)
            _exit(r);
        return r;
    }
#endif
    return dpmi_exec(mode, path, tail, envp ? envp : environ);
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
#ifdef __MSDOS_KERNEL
    /* The kernel ends the process on a signal while the program runs in
     * its place, as the default action of the program does. */
    int over = mode == P_OVERLAY && __msdos_ksession;
    if (over)
        set_exec(1);
#endif
    int err = __msdos_int21(&r);
#ifdef __MSDOS_KERNEL
    if (over && err)
        set_exec(0);
#endif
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
    if (mode != P_WAIT && mode != P_OVERLAY && mode != P_NOWAIT) {
        errno = EINVAL;
        return -1;
    }
    if (__msdos_make_tail(tail, argv) < 0
        || __msdos_find_program(path, sizeof(path), name, search) < 0)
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
