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
#include <ftw.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * File tree walks.
 */

typedef int (*nftw_fn)(const char *, const struct stat *, int, struct FTW *);

/* Walk the object at path (len bytes) and, if it is a directory, the
 * objects in it. base is the offset of its name. */
static int
walk(char *path, size_t len, int base, int level, nftw_fn fn, int flags, dev_t dev)
{
    struct stat st;
    struct FTW  ftw;
    int         type, r;
    DIR        *d;

    ftw.base = base;
    ftw.level = level;
    if ((flags & FTW_PHYS) ? lstat(path, &st) < 0 : stat(path, &st) < 0) {
        if (!(flags & FTW_PHYS) && lstat(path, &st) == 0)
            return fn(path, &st, FTW_SLN, &ftw);
        return fn(path, &st, FTW_NS, &ftw);
    }
    if ((flags & FTW_MOUNT) && level > 0 && st.st_dev != dev)
        return 0;
    if (S_ISLNK(st.st_mode))
        return fn(path, &st, FTW_SL, &ftw);
    if (!S_ISDIR(st.st_mode))
        return fn(path, &st, FTW_F, &ftw);
    d = opendir(path);
    type = d ? ((flags & FTW_DEPTH) ? FTW_DP : FTW_D) : FTW_DNR;
    if (!(flags & FTW_DEPTH) || !d) {
        r = fn(path, &st, type, &ftw);
        if (r || !d) {
            if (d)
                closedir(d);
            return r;
        }
    }
    /* The names in the directory go after a slash. */
    size_t sub = len;
    if (sub && path[sub - 1] != '/')
        path[sub++] = '/';
    for (;;) {
        struct dirent *e = readdir(d);
        size_t         n;
        if (!e)
            break;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        n = strlen(e->d_name);
        if (sub + n >= PATH_MAX) {
            closedir(d);
            path[len] = '\0';
            errno = ENAMETOOLONG;
            return -1;
        }
        memcpy(path + sub, e->d_name, n + 1);
        r = walk(path, sub + n, (int)sub, level + 1, fn, flags, level == 0 ? st.st_dev : dev);
        if (r) {
            closedir(d);
            path[len] = '\0';
            return r;
        }
    }
    path[len] = '\0';
    closedir(d);
    if (flags & FTW_DEPTH) {
        ftw.base = base;
        ftw.level = level;
        return fn(path, &st, FTW_DP, &ftw);
    }
    return 0;
}

/* Walk the tree at path. fn gets each object; a nonzero result from fn
 * stops the walk. */
int
nftw(const char *path, nftw_fn fn, int depth, int flags)
{
    char        buf[PATH_MAX];
    size_t      len = strlen(path);
    const char *slash;
    (void)depth;
    if (len >= sizeof(buf)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(buf, path, len + 1);
    slash = strrchr(path, '/');
    return walk(buf, len, slash && slash[1] ? (int)(slash - path + 1) : 0, 0, fn, flags, 0);
}

/* The function of the current ftw call. */
static int (*ftw_fn)(const char *, const struct stat *, int);

/* Give an nftw object to the ftw function. */
static int
ftw_call(const char *path, const struct stat *st, int type, struct FTW *f)
{
    (void)f;
    if (type == FTW_DP)
        type = FTW_D;
    if (type == FTW_SLN)
        type = FTW_NS;
    return ftw_fn(path, st, type);
}

/* Walk the tree at path, and follow symbolic links. */
int
ftw(const char *path, int (*fn)(const char *, const struct stat *, int), int depth)
{
    int (*old)(const char *, const struct stat *, int) = ftw_fn;
    int r;
    ftw_fn = fn;
    r = nftw(path, ftw_call, depth, 0);
    ftw_fn = old;
    return r;
}
