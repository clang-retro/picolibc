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
#include <glob.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wordexp.h>

/*
 * wordexp. This library does the shell expansions that do not need a
 * shell: tilde expansion, $NAME and ${NAME}, quote removal, field
 * splitting and path name expansion. Command substitution and
 * arithmetic expansion give WRDE_CMDSUB and WRDE_SYNTAX.
 */

/* A string that grows. */
struct buf {
    char  *s;
    size_t len, size;
    int    quoted; /* the word had quotes: do not glob it */
};

/* Add n bytes of s to b. */
static int
buf_add(struct buf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->size) {
        size_t size = (b->len + n + 1) * 2;
        char  *p = realloc(b->s, size);
        if (!p)
            return WRDE_NOSPACE;
        b->s = p;
        b->size = size;
    }
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = '\0';
    return 0;
}

/* Add one word to we. */
static int
add_word(wordexp_t *we, const char *w)
{
    size_t offs = we->we_offs;
    char **v = realloc(we->we_wordv, (offs + we->we_wordc + 2) * sizeof(char *));
    char  *c;
    if (!v)
        return WRDE_NOSPACE;
    we->we_wordv = v;
    c = strdup(w);
    if (!c)
        return WRDE_NOSPACE;
    v[offs + we->we_wordc++] = c;
    v[offs + we->we_wordc] = NULL;
    return 0;
}

/* End the word in b: glob it if it has no quotes, and add the results. */
static int
end_word(wordexp_t *we, struct buf *b, int have)
{
    int r = 0;
    if (!have)
        return 0;
    if (!b->quoted && b->s && strpbrk(b->s, "*?[")) {
        glob_t g;
        size_t i;
        if (glob(b->s, GLOB_NOCHECK, NULL, &g) == 0) {
            for (i = 0; i < (size_t)g.gl_pathc && !r; i++)
                r = add_word(we, g.gl_pathv[i]);
            globfree(&g);
            b->len = 0;
            b->quoted = 0;
            return r;
        }
    }
    r = add_word(we, b->s ? b->s : "");
    b->len = 0;
    if (b->s)
        b->s[0] = '\0';
    b->quoted = 0;
    return r;
}

/* Return nonzero if c is a character of a shell name. */
static int
name_char(int c, int first)
{
    return c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
        || (!first && c >= '0' && c <= '9');
}

/* Expand the words of the string s into we. */
int
wordexp(const char * restrict s, wordexp_t * restrict we, int flags)
{
    struct buf  b = { NULL, 0, 0, 0 };
    int         have = 0, r = 0, start = 1;
    char        q = 0;
    const char *ifs = getenv("IFS");

    if (!ifs)
        ifs = " \t\n";
    if (flags & WRDE_REUSE)
        wordfree(we);
    if (!(flags & WRDE_APPEND)) {
        size_t i;
        we->we_wordc = 0;
        if (!(flags & WRDE_DOOFFS))
            we->we_offs = 0;
        we->we_wordv = malloc((we->we_offs + 1) * sizeof(char *));
        if (!we->we_wordv)
            return WRDE_NOSPACE;
        for (i = 0; i <= we->we_offs; i++)
            we->we_wordv[i] = NULL;
    }
    while (*s && !r) {
        char c = *s;
        if (!q && strchr("|&;<>(){}\n", c) && c != '\n') {
            r = WRDE_BADCHAR;
            break;
        }
        if (c == '`' || (c == '$' && s[1] == '(')) {
            r = (flags & WRDE_NOCMD) || c == '`' || s[2] != '(' ? WRDE_CMDSUB : WRDE_SYNTAX;
            break;
        }
        if (q == '\'') {
            if (c == '\'')
                q = 0;
            else
                r = buf_add(&b, s, 1);
            s++;
            continue;
        }
        if (c == '\\') {
            if (!s[1]) {
                r = WRDE_SYNTAX;
                break;
            }
            if (q == '"' && !strchr("$`\"\\\n", s[1]))
                r = buf_add(&b, s, 1);
            if (!r && s[1] != '\n')
                r = buf_add(&b, s + 1, 1);
            b.quoted = 1;
            have = 1;
            s += 2;
            continue;
        }
        if (c == '\'' || c == '"') {
            if (q == c)
                q = 0;
            else if (!q)
                q = c;
            else
                r = buf_add(&b, s, 1);
            b.quoted = 1;
            have = 1;
            s++;
            continue;
        }
        if (c == '~' && start && !q) {
            const char *e = s + 1;
            const char *home = NULL;
            while (*e && *e != '/' && !strchr(ifs, *e))
                e++;
            if (e == s + 1) {
                home = getenv("HOME");
            } else {
                char           name[64];
                struct passwd *pw;
                size_t         n = (size_t)(e - s - 1);
                if (n < sizeof(name)) {
                    memcpy(name, s + 1, n);
                    name[n] = '\0';
                    pw = getpwnam(name);
                    if (pw)
                        home = pw->pw_dir;
                }
            }
            if (home) {
                r = buf_add(&b, home, strlen(home));
                have = 1;
                s = e;
                start = 0;
                continue;
            }
        }
        start = 0;
        if (c == '$' && (name_char(s[1], 1) || s[1] == '{')) {
            char        name[128];
            size_t      n = 0;
            const char *v;
            int         brace = s[1] == '{';
            s += 1 + brace;
            while (name_char(*s, n == 0) && n < sizeof(name) - 1)
                name[n++] = *s++;
            name[n] = '\0';
            if (brace) {
                if (*s != '}') {
                    r = WRDE_SYNTAX;
                    break;
                }
                s++;
            }
            v = getenv(name);
            if (!v && (flags & WRDE_UNDEF)) {
                r = WRDE_BADVAL;
                break;
            }
            if (!v)
                v = "";
            if (q) {
                r = buf_add(&b, v, strlen(v));
                have = 1;
            } else {
                /* Split the value at the IFS characters. */
                for (; *v && !r; v++) {
                    if (strchr(ifs, *v)) {
                        r = end_word(we, &b, have);
                        have = 0;
                    } else {
                        r = buf_add(&b, v, 1);
                        have = 1;
                    }
                }
            }
            continue;
        }
        if (!q && strchr(ifs, c)) {
            r = end_word(we, &b, have);
            have = 0;
            start = 1;
            s++;
            continue;
        }
        r = buf_add(&b, s, 1);
        have = 1;
        s++;
    }
    if (!r && q)
        r = WRDE_SYNTAX;
    if (!r)
        r = end_word(we, &b, have);
    free(b.s);
    if (r && (flags & WRDE_SHOWERR))
        fprintf(stderr, "wordexp: error %d\n", r);
    return r;
}

/* Free the words of wordexp. */
void
wordfree(wordexp_t *we)
{
    size_t i;
    if (!we->we_wordv)
        return;
    for (i = 0; i < we->we_wordc; i++)
        free(we->we_wordv[we->we_offs + i]);
    free(we->we_wordv);
    we->we_wordv = NULL;
    we->we_wordc = 0;
}
