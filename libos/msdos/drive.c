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

/* The drive and directory functions of <direct.h> and <dir.h>. */

#include "local-msdos.h"
#include <dir.h>
#include <direct.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* Make directory PATH: mkdir without a mode, as in the DOS compilers. */
int
_mkdir(const char *path)
{
    return (mkdir)(path, 0777);
}

/* Return the current drive (INT 21h function 19h): 0 is A:. */
int
getdisk(void)
{
    struct __msdos_regs r = { .ax = 0x1900 };
    __msdos_int21(&r);
    return r.ax & 0xff;
}

/* Make DRIVE (0 is A:) the current drive (INT 21h function 0Eh). Return
 * the number of drives that DOS gives. */
int
setdisk(int drive)
{
    struct __msdos_regs r = { .ax = 0x0e00, .dx = (uint16_t)(drive & 0xff) };
    __msdos_int21(&r);
    return r.ax & 0xff;
}

/* Return the current drive: 1 is A:. */
int
_getdrive(void)
{
    return getdisk() + 1;
}

/* Make DRIVE (1 is A:) the current drive. Return 0, or -1 when the drive
 * did not become the current drive. */
int
_chdrive(int drive)
{
    if (drive < 1 || drive > 26) {
        errno = EACCES;
        return -1;
    }
    setdisk(drive - 1);
    if (getdisk() != drive - 1) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

/* Put the current directory of DRIVE (0 the current drive, 1 is A:) in
 * DIR, as DOS gives it (INT 21h function 47h): no drive and no first
 * backslash. DIR has room for 64 bytes. Return 0, or -1 and set errno. */
int
getcurdir(int drive, char *dir)
{
    struct __msdos_regs r
        = { .ax = 0x4700, .dx = (uint16_t)drive, .si = __MSDOS_OFF(dir), .ds = __MSDOS_SEG(dir) };
    if (__msdos_int21(&r)) {
        __msdos_error(r.ax);
        return -1;
    }
    return 0;
}

/* Put the current directory of DRIVE (0 the current drive, 1 is A:) in
 * BUF as "X:\PATH". With a null BUF, allocate MAXLEN bytes or more.
 * Return the buffer, or NULL and set errno. */
char *
_getdcwd(int drive, char *buf, int maxlen)
{
    char path[64 + 3];
    path[0] = (char)('A' + (drive ? drive - 1 : getdisk()));
    path[1] = ':';
    path[2] = '\\';
    if (getcurdir(drive, path + 3) < 0)
        return NULL;
    size_t len = strlen(path) + 1;
    if (!buf) {
        if ((size_t)maxlen < len)
            maxlen = (int)len;
        buf = malloc((size_t)maxlen);
        if (!buf) {
            errno = ENOMEM;
            return NULL;
        }
    } else if (maxlen <= 0 || (size_t)maxlen < len) {
        errno = ERANGE;
        return NULL;
    }
    memcpy(buf, path, len);
    return buf;
}
