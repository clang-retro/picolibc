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

/* <io.h> of the DOS compilers: the low-level file calls of Microsoft C
 * and Borland C, setmode and the file mode flags. */

#ifndef _IO_H_
#define _IO_H_

#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#ifdef __I86__

#include <sys/cdefs.h>

_BEGIN_STD_C

int   remove(const char *__path);
int   rename(const char *__old, const char *__new);
char *mktemp(char *__template);

/* The length of the file __fd in bytes, or -1. */
long  filelength(int __fd);
/* Make the file __fd __size bytes long. A longer file gets zeros. */
int   chsize(int __fd, long __size);
/* 1 at the end of the file __fd, 0 before it, -1 on error. */
int   eof(int __fd);
/* The position in the file __fd, or -1. */
long  tell(int __fd);
/* open with the sharing mode __shflag (SH_DENYRW and the others of
 * <share.h>). */
int   sopen(const char *__path, int __flags, int __shflag, ...);

/* Lock or unlock (locking of Microsoft C) __nbytes bytes from the
 * position of the file __fd. */
#define LK_UNLCK  0 /* unlock */
#define LK_LOCK   1 /* lock; try 10 times, 1 second apart */
#define LK_NBLCK  2 /* lock; try once */
#define LK_RLCK   3 /* as LK_LOCK */
#define LK_NBRLCK 4 /* as LK_NBLCK */
int locking(int __fd, int __mode, long __nbytes);
/* Lock and unlock (Borland C) __length bytes at __offset of the file. */
int lock(int __fd, long __offset, long __length);
int unlock(int __fd, long __offset, long __length);

/* The DOS calls of Borland C, without the text mode of this library:
 * _open (function 3Dh, __flags has the access and the sharing mode),
 * _creat (3Ch), creatnew (5Bh), creattemp (5Ah, __path is a directory
 * that ends with a backslash and gets the name), _read (3Fh), _write
 * (40h) and _close (3Eh). __attrib holds the attributes FA_RDONLY and
 * the others of <dir.h>. */
int _open(const char *__path, int __flags);
int _creat(const char *__path, int __attrib);
int creatnew(const char *__path, int __attrib);
int creattemp(char *__path, int __attrib);
int _read(int __fd, void *__buf, unsigned __len);
int _write(int __fd, const void *__buf, unsigned __len);
int _close(int __fd);
/* Get (__func 0) or set (__func 1, the next argument is the attributes)
 * the attributes of the file __path. Return them, or -1. */
int _chmod(const char *__path, int __func, ...);

/* The date and the time of a file. */
struct ftime {
    unsigned ft_tsec  : 5; /* seconds / 2 */
    unsigned ft_min   : 6;
    unsigned ft_hour  : 5;
    unsigned ft_day   : 5;
    unsigned ft_month : 4;
    unsigned ft_year  : 7; /* years since 1980 */
};
int getftime(int __fd, struct ftime *__ft);
int setftime(int __fd, struct ftime *__ft);

/* Device control (INT 21h function 44h): AL = __func, BX = __fd, and for
 * some functions DS:DX = a pointer and CX = a count, the next arguments.
 * Return DX for function 0, AX for the others, or -1. */
int ioctl(int __fd, int __func, ...);

_END_STD_C

#endif /* __I86__ */

#endif /* _IO_H_ */
