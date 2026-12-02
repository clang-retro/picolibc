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
#include <fnmatch.h>
#include <glob.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/*
 * glob. The pattern is split at each slash. A part with *, ? or [ is
 * matched with fnmatch against the names in the directory; another part
 * is added as it is.
 */

/* Return nonzero if s has a pattern character. */
static int
has_magic(const char *s, size_t n, int noescape)
{
    size_t i;
    for (i = 0; i < n; i++) {
        if (s[i] == '\\' && !noescape && i + 1 < n) {
            i++;
            continue;
        }
        if (s[i] == '*' || s[i] == '?' || s[i] == '[')
            return 1;
    }
    return 0;
}

/* Add a copy of path to the results. Returns 0 or GLOB_NOSPACE. */
static int
add_path(glob_t *g, const char *path, int mark)
{
    size_t      n = strlen(path);
    char      **v;
    char       *p;
    struct stat st;
    size_t      offs = (g->gl_flags & GLOB_DOOFFS) ? (size_t)g->gl_offs : 0;

    if (mark && stat(path, &st) == 0 && S_ISDIR(st.st_mode) && n && path[n - 1] != '/')
        mark = 1;
    else
        mark = 0;
    v = realloc(g->gl_pathv, (offs + (size_t)g->gl_pathc + 2) * sizeof(char *));
    if (!v)
        return GLOB_NOSPACE;
    g->gl_pathv = v;
    p = malloc(n + 1 + (size_t)mark);
    if (!p)
        return GLOB_NOSPACE;
    memcpy(p, path, n);
    if (mark)
        p[n++] = '/';
    p[n] = '\0';
    v[offs + (size_t)g->gl_pathc++] = p;
    v[offs + (size_t)g->gl_pathc] = NULL;
    g->gl_matchc++;
    return 0;
}

/* Expand pattern pat, which goes after the directory path dir (dlen
 * bytes). */
static int
expand(glob_t *g, char *dir, size_t dlen, const char *pat, int flags,
       int (*errfunc)(const char *, int))
{
    const char *slash;
    size_t      n;
    int         noescape = flags & GLOB_NOESCAPE;

    while (*pat == '/') {
        if (dlen + 1 >= PATH_MAX)
            return 0;
        dir[dlen++] = '/';
        dir[dlen] = '\0';
        pat++;
    }
    if (!*pat)
        return add_path(g, dir, flags & GLOB_MARK);
    slash = strchr(pat, '/');
    n = slash ? (size_t)(slash - pat) : strlen(pat);
    if (!has_magic(pat, n, noescape)) {
        struct stat st;
        size_t      i, j = dlen;
        for (i = 0; i < n && j + 1 < PATH_MAX; i++) {
            if (pat[i] == '\\' && !noescape && i + 1 < n)
                i++;
            dir[j++] = pat[i];
        }
        dir[j] = '\0';
        if (!slash)
            return lstat(dir, &st) == 0 ? add_path(g, dir, flags & GLOB_MARK) : 0;
        return expand(g, dir, j, slash, flags, errfunc);
    }
    {
        char           part[NAME_MAX + 1];
        DIR           *d;
        struct dirent *e;
        int            r = 0;

        if (n > NAME_MAX)
            return 0;
        memcpy(part, pat, n);
        part[n] = '\0';
        d = opendir(dlen ? dir : ".");
        if (!d) {
            if ((errfunc && errfunc(dlen ? dir : ".", errno)) || (flags & GLOB_ERR))
                return GLOB_ABEND;
            return 0;
        }
        while ((e = readdir(d))) {
            size_t m = strlen(e->d_name);
            if (e->d_name[0] == '.' && part[0] != '.')
                continue;
            if (fnmatch(part, e->d_name, (noescape ? FNM_NOESCAPE : 0) | FNM_PERIOD) != 0)
                continue;
            if (dlen + m >= PATH_MAX)
                continue;
            memcpy(dir + dlen, e->d_name, m + 1);
            if (slash) {
                struct stat st;
                if (stat(dir, &st) < 0 || !S_ISDIR(st.st_mode))
                    continue;
                r = expand(g, dir, dlen + m, slash, flags, errfunc);
            } else {
                r = add_path(g, dir, flags & GLOB_MARK);
            }
            if (r)
                break;
        }
        closedir(d);
        dir[dlen] = '\0';
        return r;
    }
}

/* Compare two strings for qsort. */
static int
compare(const void *a, const void *b)
{
    return strcmp(*(char * const *)a, *(char * const *)b);
}

/* Find the paths that match pattern and put them in g->gl_pathv. */
int
glob(const char * restrict pattern, int flags, int (*errfunc)(const char *, int),
     glob_t * restrict g)
{
    char   dir[PATH_MAX];
    size_t first, offs;
    int    r;

    if (!(flags & GLOB_APPEND)) {
        g->gl_pathc = 0;
        g->gl_pathv = NULL;
        if (!(flags & GLOB_DOOFFS))
            g->gl_offs = 0;
    }
    g->gl_flags = flags;
    g->gl_matchc = 0;
    offs = (flags & GLOB_DOOFFS) ? (size_t)g->gl_offs : 0;
    if (!g->gl_pathv) {
        size_t i;
        g->gl_pathv = malloc((offs + 1) * sizeof(char *));
        if (!g->gl_pathv)
            return GLOB_NOSPACE;
        for (i = 0; i <= offs; i++)
            g->gl_pathv[i] = NULL;
    }
    first = (size_t)g->gl_pathc;
    dir[0] = '\0';
    r = expand(g, dir, 0, pattern, flags, errfunc);
    if (r)
        return r;
    if ((size_t)g->gl_pathc == first) {
        if (flags & GLOB_NOCHECK)
            return add_path(g, pattern, 0);
        return GLOB_NOMATCH;
    }
    if (!(flags & GLOB_NOSORT))
        qsort(g->gl_pathv + offs + first, (size_t)g->gl_pathc - first, sizeof(char *), compare);
    return 0;
}

/* Free the results of glob. */
void
globfree(glob_t *g)
{
    size_t offs = (g->gl_flags & GLOB_DOOFFS) ? (size_t)g->gl_offs : 0;
    int    i;
    if (!g->gl_pathv)
        return;
    for (i = 0; i < g->gl_pathc; i++)
        free(g->gl_pathv[offs + (size_t)i]);
    free(g->gl_pathv);
    g->gl_pathv = NULL;
    g->gl_pathc = 0;
}
