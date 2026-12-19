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

/* The low-level file calls of Microsoft C and Borland C in <io.h>: file
 * lengths, record locks, the direct DOS file calls, file times and device
 * control. */

#include "local-msdos.h"
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>

/* Do the DOS call in *R. Return 0, or -1 and set errno. */
static int
call(struct __msdos_regs *r)
{
    if (__msdos_int21(r))
        return __msdos_error(r->ax);
    return 0;
}

/* Return the length of the file FD in bytes, or -1. The position does not
 * change. */
long
filelength(int fd)
{
    off_t cur = lseek(fd, 0, SEEK_CUR);
    if (cur < 0)
        return -1;
    off_t end = lseek(fd, 0, SEEK_END);
    lseek(fd, cur, SEEK_SET);
    return (long)end;
}

/* Make the file FD SIZE bytes long. A longer file gets zeros at the end.
 * The position does not change. Return 0, or -1 and set errno. */
int
chsize(int fd, long size)
{
    long len = filelength(fd);
    if (len < 0)
        return -1;
    if (size <= len)
        return ftruncate(fd, (off_t)size);
    off_t cur = lseek(fd, 0, SEEK_CUR);
    lseek(fd, 0, SEEK_END);
    static const char zeros[128];
    int               ret = 0;
    while (len < size) {
        long                n = size - len > (long)sizeof(zeros) ? (long)sizeof(zeros) : size - len;
        struct __msdos_regs r = { .ax = 0x4000,
                                  .bx = (uint16_t)fd,
                                  .cx = (uint16_t)n,
                                  .dx = __MSDOS_OFF(zeros),
                                  .ds = __MSDOS_SEG(zeros) };
        if (call(&r) < 0) {
            ret = -1;
            break;
        }
        if (r.ax != n) {
            errno = ENOSPC;
            ret = -1;
            break;
        }
        len += n;
    }
    lseek(fd, cur, SEEK_SET);
    return ret;
}

/* Return 1 at the end of the file FD, 0 before it, or -1 on error. */
int
eof(int fd)
{
    off_t cur = lseek(fd, 0, SEEK_CUR);
    if (cur < 0)
        return -1;
    long len = filelength(fd);
    if (len < 0)
        return -1;
    return cur >= len;
}

/* Return the position in the file FD, or -1. */
long
tell(int fd)
{
    return (long)lseek(fd, 0, SEEK_CUR);
}

/* Lock (FN 0) or unlock (FN 1) LENGTH bytes at OFFSET of the file FD
 * (INT 21h function 5Ch). Return 0, or -1 and set errno. */
static int
lockcall(int fn, int fd, long offset, long length)
{
    struct __msdos_regs r = { .ax = (uint16_t)(0x5c00 | fn),
                              .bx = (uint16_t)fd,
                              .cx = (uint16_t)((unsigned long)offset >> 16),
                              .dx = (uint16_t)offset,
                              .si = (uint16_t)((unsigned long)length >> 16),
                              .di = (uint16_t)length };
    return call(&r);
}

/* Borland C: lock LENGTH bytes at OFFSET of the file FD. */
int
lock(int fd, long offset, long length)
{
    return lockcall(0, fd, offset, length);
}

/* Borland C: unlock LENGTH bytes at OFFSET of the file FD. */
int
unlock(int fd, long offset, long length)
{
    return lockcall(1, fd, offset, length);
}

/* Microsoft C: lock or unlock NBYTES bytes from the position of the file
 * FD, by MODE (LK_LOCK and the others). LK_LOCK and LK_RLCK try 10 times,
 * 1 second apart. Return 0, or -1 and set errno (EDEADLOCK when the lock
 * stays). */
int
locking(int fd, int mode, long nbytes)
{
    off_t pos = lseek(fd, 0, SEEK_CUR);
    if (pos < 0)
        return -1;
    if (mode == LK_UNLCK)
        return lockcall(1, fd, (long)pos, nbytes);
    int tries = (mode == LK_LOCK || mode == LK_RLCK) ? 10 : 1;
    for (;;) {
        if (lockcall(0, fd, (long)pos, nbytes) == 0)
            return 0;
        if (--tries == 0)
            break;
        sleep(1);
    }
    errno = EDEADLOCK;
    return -1;
}

/* Open PATH with DOS function 3Dh. FLAGS has the access mode (O_RDONLY,
 * O_WRONLY or O_RDWR) and the sharing mode. Return the handle, or -1. */
int
_open(const char *path, int flags)
{
    struct __msdos_regs r = { .ax = (uint16_t)(0x3d00 | (flags & 0x73)),
                              .dx = __MSDOS_OFF(path),
                              .ds = __MSDOS_SEG(path) };
    if (call(&r))
        return -1;
    __msdos_set_fdflags(r.ax, 0);
    return r.ax;
}

/* Create PATH with ATTRIB by DOS function FN. Return the handle, or -1. */
static int
create(uint16_t fn, const char *path, int attrib)
{
    struct __msdos_regs r
        = { .ax = fn, .cx = (uint16_t)attrib, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path) };
    if (call(&r))
        return -1;
    __msdos_set_fdflags(r.ax, 0);
    return r.ax;
}

/* Create or empty the file PATH with the attributes ATTRIB (3Ch). */
int
_creat(const char *path, int attrib)
{
    int fd = create(0x3c00, path, attrib);
    if (fd >= 0) {
        /* DOS empties an existing file, but some emulators (emu2) do not;
         * writing 0 bytes at the start empties it anyway (as open.c). */
        struct __msdos_regs w = { .ax = 0x4000, .bx = (uint16_t)fd };
        __msdos_int21(&w);
    }
    return fd;
}

/* Create the file PATH, which must not exist (5Bh). */
int
creatnew(const char *path, int attrib)
{
    return create(0x5b00, path, attrib);
}

/* Create a file with a new name in the directory PATH, which ends with a
 * backslash and has room for 13 more characters (5Ah). DOS puts the name
 * at the end of PATH. */
int
creattemp(char *path, int attrib)
{
    return create(0x5a00, path, attrib);
}

/* Read LEN bytes from FD to BUF (3Fh), with no text mode. Return the
 * bytes read, or -1. */
int
_read(int fd, void *buf, unsigned len)
{
    struct __msdos_regs r = {
        .ax = 0x3f00, .bx = (uint16_t)fd, .cx = len, .dx = __MSDOS_OFF(buf), .ds = __MSDOS_SEG(buf)
    };
    if (call(&r))
        return -1;
    return r.ax;
}

/* Write LEN bytes from BUF to FD (40h), with no text mode. Return the
 * bytes written, or -1. */
int
_write(int fd, const void *buf, unsigned len)
{
    struct __msdos_regs r = {
        .ax = 0x4000, .bx = (uint16_t)fd, .cx = len, .dx = __MSDOS_OFF(buf), .ds = __MSDOS_SEG(buf)
    };
    if (call(&r))
        return -1;
    return r.ax;
}

/* Close FD (3Eh). Return 0, or -1. */
int
_close(int fd)
{
    struct __msdos_regs r = { .ax = 0x3e00, .bx = (uint16_t)fd };
    return call(&r);
}

/* Get (FUNC 0) or set (FUNC 1) the attributes of PATH (function 43h).
 * Return the attributes, or -1. */
int
_chmod(const char *path, int func, ...)
{
    uint16_t attrib = 0;
    if (func) {
        va_list ap;
        va_start(ap, func);
        attrib = (uint16_t)va_arg(ap, int);
        va_end(ap);
    }
    struct __msdos_regs r = { .ax = (uint16_t)(0x4300 | (func & 1)),
                              .cx = attrib,
                              .dx = __MSDOS_OFF(path),
                              .ds = __MSDOS_SEG(path) };
    if (call(&r))
        return -1;
    return func ? attrib : r.cx;
}

/* The two words of struct ftime: the DOS time, then the DOS date. */
union ftime_words {
    struct ftime ft;
    uint16_t     w[2];
};

/* Put the date and the time of the file FD in *FT. Return 0, or -1. */
int
getftime(int fd, struct ftime *ft)
{
    struct __msdos_regs r = { .ax = 0x5700, .bx = (uint16_t)fd };
    if (call(&r))
        return -1;
    union ftime_words u;
    u.w[0] = r.cx;
    u.w[1] = r.dx;
    *ft = u.ft;
    return 0;
}

/* Set the date and the time of the file FD from *FT. Return 0, or -1. */
int
setftime(int fd, struct ftime *ft)
{
    union ftime_words u;
    u.ft = *ft;
    struct __msdos_regs r = { .ax = 0x5701, .bx = (uint16_t)fd, .cx = u.w[0], .dx = u.w[1] };
    return call(&r);
}

/* Device control: INT 21h function 44h, subfunction FUNC, for FD. The
 * next arguments, when given, are the pointer for DS:DX and the count for
 * CX. Functions 0 and 1 take the device word in DX (as an int). Return
 * DX for function 0, AX for the others, or -1 and set errno. */
int
ioctl(int fd, int func, ...)
{
    va_list ap;
    va_start(ap, func);
    if (__MSDOS_FDOPS_FD(fd)) {
        /* A descriptor of __msdos_fdops: func is its request, and the
         * argument is a pointer. */
        void *arg = va_arg(ap, void *);
        va_end(ap);
        if (!__msdos_fdops->ioctl) {
            errno = ENOTTY;
            return -1;
        }
        return __msdos_fdops->ioctl(fd, (unsigned)func, arg);
    }
    struct __msdos_regs r = { .ax = (uint16_t)(0x4400 | (func & 0xff)), .bx = (uint16_t)fd };
    switch (func) {
    case 0:
    case 6:
    case 7:
        break;
    case 1:
        r.dx = (uint16_t)va_arg(ap, int);
        break;
    default: {
        void *arg = va_arg(ap, void *);
        r.dx = __MSDOS_OFF(arg);
        r.ds = __MSDOS_SEG(arg);
        r.cx = (uint16_t)va_arg(ap, int);
        break;
    }
    }
    va_end(ap);
    if (call(&r))
        return -1;
    return func == 0 ? r.dx : r.ax;
}
