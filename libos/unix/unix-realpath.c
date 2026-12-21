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

#define _DEFAULT_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * realpath for all the UNIX layers, for SCO, AIX and AIX PS/2, and for
 * the Linux layer. It
 * uses getcwd, lstat and readlink of the OS layer.
 */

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
            /* Put the link text in front of the rest of the path, with a
             * slash between them only when there is a rest. */
            if (rest[0]) {
                memmove(rest + l + 1, rest, strlen(rest) + 1);
                rest[l] = '/';
            } else {
                rest[l] = '\0';
            }
            memcpy(rest, link, (size_t)l);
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
