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
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * getcwd. If the OS layer has a kernel call (__unix_getcwd), use it.
 * If not, find the name of each directory in its parent, up to the root.
 */

char *__unix_getcwd(char *buf, size_t size) __weak;

/* Find the path of the current directory by walking up with "..". */
static char *
walk_getcwd(char *buf, size_t size)
{
    char        path[PATH_MAX];
    char        up[PATH_MAX];
    struct stat cur, parent, root, st;
    char       *p = path + PATH_MAX - 1;
    size_t      len, uplen;

    if (stat("/", &root) < 0 || stat(".", &cur) < 0)
        return NULL;
    *p = '\0';
    strcpy(up, "..");
    uplen = 2;
    while (cur.st_dev != root.st_dev || cur.st_ino != root.st_ino) {
        DIR           *d;
        struct dirent *e;
        int            found = 0;

        if (stat(up, &parent) < 0 || !(d = opendir(up)))
            return NULL;
        while ((e = readdir(d))) {
            char   name[PATH_MAX];
            size_t n = strlen(e->d_name);
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            if (uplen + 1 + n >= sizeof(name))
                continue;
            memcpy(name, up, uplen);
            name[uplen] = '/';
            memcpy(name + uplen + 1, e->d_name, n + 1);
            if (lstat(name, &st) < 0 || st.st_dev != cur.st_dev || st.st_ino != cur.st_ino)
                continue;
            if ((size_t)(p - path) < n + 2) {
                closedir(d);
                errno = ERANGE;
                return NULL;
            }
            p -= n;
            memcpy(p, e->d_name, n);
            *--p = '/';
            found = 1;
            break;
        }
        closedir(d);
        if (!found) {
            errno = ENOENT;
            return NULL;
        }
        cur = parent;
        if (uplen + 3 >= sizeof(up)) {
            errno = ERANGE;
            return NULL;
        }
        strcpy(up + uplen, "/..");
        uplen += 3;
    }
    if (!*p)
        *--p = '/';
    len = (size_t)(path + PATH_MAX - 1 - p);
    if (len + 1 > size) {
        errno = ERANGE;
        return NULL;
    }
    memcpy(buf, p, len + 1);
    return buf;
}

/* Put the path of the current directory in buf. If buf is NULL, get a
 * buffer with malloc. */
char *
getcwd(char *buf, size_t size)
{
    char *mine = NULL, *r;
    if (!buf) {
        if (size == 0)
            size = PATH_MAX;
        buf = mine = malloc(size);
        if (!buf)
            return NULL;
    } else if (size == 0) {
        errno = EINVAL;
        return NULL;
    }
    r = __unix_getcwd ? __unix_getcwd(buf, size) : NULL;
    if (!r)
        r = walk_getcwd(buf, size);
    if (!r)
        free(mine);
    return r;
}

/* The old BSD form of getcwd. buf must have PATH_MAX bytes. */
char *
getwd(char *buf)
{
    return getcwd(buf, PATH_MAX);
}
