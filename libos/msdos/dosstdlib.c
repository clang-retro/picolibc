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

/* The <stdlib.h> functions of DOS compilers that are not in the C
 * library: ltoa and ultoa, the path functions _fullpath, _makepath,
 * _splitpath and _searchenv, the bit rotations, onexit and randomize. */

#include "local-msdos.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* Write V as digits of base RADIX (2 to 36) to BUF, with a minus sign
 * when NEG. Return BUF. */
static char *
digits(unsigned long v, int neg, char *buf, int radix)
{
    char  tmp[34];
    char *p = tmp;
    if (radix < 2 || radix > 36) {
        *buf = 0;
        return buf;
    }
    do {
        unsigned d = (unsigned)(v % (unsigned)radix);
        *p++ = (char)(d < 10 ? '0' + d : 'a' + d - 10);
        v /= (unsigned)radix;
    } while (v);
    char *o = buf;
    if (neg)
        *o++ = '-';
    while (p > tmp)
        *o++ = *--p;
    *o = 0;
    return buf;
}

/* Write V as digits of base RADIX to BUF. Only base 10 has a sign. */
char *
ltoa(long v, char *buf, int radix)
{
    if (radix == 10 && v < 0)
        return digits(0UL - (unsigned long)v, 1, buf, radix);
    return digits((unsigned long)v, 0, buf, radix);
}

/* Write V as digits of base RADIX to BUF. */
char *
ultoa(unsigned long v, char *buf, int radix)
{
    return digits(v, 0, buf, radix);
}

/* Put the full path of PATH in BUF of SIZE bytes, or in a new block from
 * malloc when BUF is NULL. The file does not have to exist. Return the
 * path, or NULL and set errno. */
char *
_fullpath(char *buf, const char *path, size_t size)
{
    /* INT 21h function 60h (TRUENAME) makes the full path. */
    static char         full[128];
    struct __msdos_regs r = { .ax = 0x6000,
                              .si = __MSDOS_OFF(path),
                              .ds = __MSDOS_SEG(path),
                              .di = __MSDOS_OFF(full),
                              .es = __MSDOS_SEG(full) };
    if (__msdos_int21(&r)) {
        __msdos_error(r.ax);
        return NULL;
    }
    size_t len = strlen(full) + 1;
    if (!buf) {
        buf = malloc(size > len ? size : len);
        if (!buf)
            return NULL;
    } else if (len > size) {
        errno = ERANGE;
        return NULL;
    }
    memcpy(buf, full, len);
    return buf;
}

/* Make PATH from DRIVE, DIR, FNAME and EXT. Each part can be NULL or
 * empty. A backslash comes after DIR and a dot before EXT when they do
 * not have them. */
void
_makepath(char *path, const char *drive, const char *dir, const char *fname, const char *ext)
{
    char *p = path;
    if (drive && *drive) {
        *p++ = *drive;
        *p++ = ':';
    }
    if (dir && *dir) {
        size_t n = strlen(dir);
        memcpy(p, dir, n);
        p += n;
        if (dir[n - 1] != '\\' && dir[n - 1] != '/')
            *p++ = '\\';
    }
    if (fname) {
        size_t n = strlen(fname);
        memcpy(p, fname, n);
        p += n;
    }
    if (ext && *ext) {
        if (*ext != '.')
            *p++ = '.';
        size_t n = strlen(ext);
        memcpy(p, ext, n);
        p += n;
    }
    *p = 0;
}

/* Copy N characters from S to OUT (when it is not NULL) and end it. */
static void
part(char *out, const char *s, size_t n)
{
    if (out) {
        memcpy(out, s, n);
        out[n] = 0;
    }
}

/* Split PATH into DRIVE ("C:"), DIR (with its last backslash), FNAME and
 * EXT (with its dot). Each output can be NULL. */
void
_splitpath(const char *path, char *drive, char *dir, char *fname, char *ext)
{
    const char *p = path;
    if (p[0] && p[1] == ':') {
        part(drive, p, 2);
        p += 2;
    } else
        part(drive, p, 0);
    const char *name = p;
    for (const char *q = p; *q; q++)
        if (*q == '\\' || *q == '/')
            name = q + 1;
    part(dir, p, (size_t)(name - p));
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name)
        dot = name + strlen(name);
    part(fname, name, (size_t)(dot - name));
    part(ext, dot, strlen(dot));
}

/* Find NAME in the current directory, then in each directory of the
 * environment variable VAR (separated by semicolons). Put its full path
 * in BUF (at least _MAX_PATH bytes), or an empty string. */
void
_searchenv(const char *name, const char *var, char *buf)
{
    if (access(name, F_OK) == 0 && _fullpath(buf, name, _MAX_PATH))
        return;
    const char *list = getenv(var);
    char        try[_MAX_PATH];
    while (list && *list) {
        const char *end = strchr(list, ';');
        size_t      n = end ? (size_t)(end - list) : strlen(list);
        size_t      len = strlen(name);
        if (n && n + 1 + len < sizeof(try)) {
            memcpy(try, list, n);
            if (try[n - 1] != '\\' && try[n - 1] != '/')
                try[n++] = '\\';
            memcpy(try + n, name, len + 1);
            if (access(try, F_OK) == 0 && _fullpath(buf, try, _MAX_PATH))
                return;
        }
        list = end ? end + 1 : NULL;
    }
    *buf = 0;
}

/* Rotate the 32 bits of V left by SHIFT. */
unsigned long
_lrotl(unsigned long v, int shift)
{
    shift &= 31;
    return shift ? (v << shift) | (v >> (32 - shift)) : v;
}

/* Rotate the 32 bits of V right by SHIFT. */
unsigned long
_lrotr(unsigned long v, int shift)
{
    shift &= 31;
    return shift ? (v >> shift) | (v << (32 - shift)) : v;
}

/* Rotate the 16 bits of V left by SHIFT. */
unsigned int
_rotl(unsigned int v, int shift)
{
    shift &= 15;
    return shift ? (unsigned int)((v << shift) | (v >> (16 - shift))) : v;
}

/* Rotate the 16 bits of V right by SHIFT. */
unsigned int
_rotr(unsigned int v, int shift)
{
    shift &= 15;
    return shift ? (unsigned int)((v >> shift) | (v << (16 - shift))) : v;
}

/* The functions of onexit. A function pointer can be larger than a data
 * pointer, thus on_exit gets the index in this table. */
#define ONEXIT_MAX 32
static onexit_t onexit_fn[ONEXIT_MAX];
static int      onexit_count;

/* Call the onexit function at index ARG. */
static void
onexit_call(int status, void *arg)
{
    (void)status;
    onexit_fn[(uintptr_t)arg]();
}

/* Make exit call FN, as atexit does. Return FN, or NULL when 32 functions
 * are registered already. */
onexit_t
onexit(onexit_t fn)
{
    if (onexit_count >= ONEXIT_MAX)
        return NULL;
    onexit_fn[onexit_count] = fn;
    if (on_exit(onexit_call, (void *)(uintptr_t)onexit_count) != 0)
        return NULL;
    onexit_count++;
    return fn;
}

/* Start rand with a seed from the clock. */
void
randomize(void)
{
    srand((unsigned)time(NULL));
}
