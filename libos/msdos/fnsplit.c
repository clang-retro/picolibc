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

/* fnsplit, fnmerge and searchpath of <dir.h>. */

#include <dir.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Copy at most MAX - 1 bytes of the N bytes at SRC to DST, if DST is not
 * null, and end it with a NUL. */
static void
part(char *dst, const char *src, size_t n, size_t max)
{
    if (!dst)
        return;
    if (n >= max)
        n = max - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

/* Split PATH into the drive, directory, name and extension. */
int
fnsplit(const char *path, char *drive, char *dir, char *name, char *ext)
{
    int         flags = 0;
    const char *p = path;
    while (*p == ' ')
        p++;
    if (strpbrk(p, "*?"))
        flags |= WILDCARDS;
    if (p[0] && p[1] == ':') {
        part(drive, p, 2, MAXDRIVE);
        p += 2;
        flags |= DRIVE;
    } else
        part(drive, p, 0, MAXDRIVE);
    const char *base = p;
    for (const char *s = p; *s; s++)
        if (*s == '\\' || *s == '/')
            base = s + 1;
    if (base > p)
        flags |= DIRECTORY;
    part(dir, p, (size_t)(base - p), MAXDIR);
    /* "." and ".." are names, not extensions. */
    const char *dot = NULL;
    if (strcmp(base, ".") != 0 && strcmp(base, "..") != 0)
        dot = strrchr(base, '.');
    size_t nlen = dot ? (size_t)(dot - base) : strlen(base);
    if (nlen)
        flags |= FILENAME;
    part(name, base, nlen, MAXFILE);
    if (dot) {
        flags |= EXTENSION;
        part(ext, dot, strlen(dot), MAXEXT);
    } else
        part(ext, base, 0, MAXEXT);
    return flags;
}

/* Make PATH from the parts. A backslash goes after a directory that does
 * not end with one, and a dot before an extension that does not start
 * with one. */
void
fnmerge(char *path, const char *drive, const char *dir, const char *name, const char *ext)
{
    char *d = path;
    if (drive && *drive) {
        *d++ = drive[0];
        *d++ = ':';
    }
    if (dir && *dir) {
        size_t n = strlen(dir);
        memcpy(d, dir, n);
        d += n;
        if (dir[n - 1] != '\\' && dir[n - 1] != '/')
            *d++ = '\\';
    }
    if (name && *name) {
        size_t n = strlen(name);
        memcpy(d, name, n);
        d += n;
    }
    if (ext && *ext) {
        if (*ext != '.')
            *d++ = '.';
        size_t n = strlen(ext);
        memcpy(d, ext, n);
        d += n;
    }
    *d = '\0';
}

/* Put DIR, a backslash if it needs one, and FILE in BUF. Return BUF if
 * that file exists, else NULL. */
static char *
try_dir(char *buf, const char *dir, size_t dlen, const char *file)
{
    size_t flen = strlen(file);
    if (dlen + flen + 2 > MAXPATH)
        return NULL;
    memcpy(buf, dir, dlen);
    if (dlen && dir[dlen - 1] != '\\' && dir[dlen - 1] != '/' && dir[dlen - 1] != ':')
        buf[dlen++] = '\\';
    memcpy(buf + dlen, file, flen + 1);
    return access(buf, F_OK) == 0 ? buf : NULL;
}

/* Find FILE in the current directory, then in the directories of PATH.
 * Return its full path in a static buffer, or NULL. */
char *
searchpath(const char *file)
{
    static char buf[MAXPATH];
    char        cwd[MAXPATH];
    if (strpbrk(file, "\\/:"))
        return try_dir(buf, "", 0, file);
    if (getcwd(cwd, sizeof(cwd)) && try_dir(buf, cwd, strlen(cwd), file))
        return buf;
    const char *p = getenv("PATH");
    while (p && *p) {
        const char *end = strchr(p, ';');
        size_t      n = end ? (size_t)(end - p) : strlen(p);
        if (n && try_dir(buf, p, n, file))
            return buf;
        p = end ? end + 1 : NULL;
    }
    return NULL;
}
