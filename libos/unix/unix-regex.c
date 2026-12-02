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
#include <libgen.h>
#include <re_comp.h>
#include <regex.h>
#include <regexp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/*
 * The old regular expression calls: <regexp.h> (step and advance),
 * <re_comp.h> and regcmp/regex of <libgen.h>. They use regcomp and
 * regexec with basic regular expressions.
 */

char *loc1, *loc2, *locs;
char *__loc1;

char *regcmp(const char *s, ...);
char *regex(const char *re, const char *subject, ...);

/* A compiled expression of <regexp.h>, found by the address of its
 * expbuf. */
struct regexp_cache {
    const char *expbuf;
    char       *text;
    regex_t     re;
};

#define REGEXP_CACHE 8

static struct regexp_cache cache[REGEXP_CACHE];
static int                 cache_next;

/* Return the compiled form of the expression text in expbuf. */
static regex_t *
regexp_get(const char *expbuf)
{
    int i;
    for (i = 0; i < REGEXP_CACHE; i++)
        if (cache[i].expbuf == expbuf && cache[i].text && !strcmp(cache[i].text, expbuf))
            return &cache[i].re;
    i = cache_next;
    cache_next = (cache_next + 1) % REGEXP_CACHE;
    if (cache[i].text) {
        regfree(&cache[i].re);
        free(cache[i].text);
        cache[i].text = NULL;
    }
    if (regcomp(&cache[i].re, expbuf, 0) != 0)
        return NULL;
    cache[i].text = strdup(expbuf);
    if (!cache[i].text) {
        regfree(&cache[i].re);
        return NULL;
    }
    cache[i].expbuf = expbuf;
    return &cache[i].re;
}

/* Compile the expression text in expbuf. Returns 0, or 41 (a bad
 * expression) for ERROR(). */
int
__regexp_compile(char *expbuf, const char *endbuf)
{
    (void)endbuf;
    return regexp_get(expbuf) ? 0 : 41;
}

/* Find the expression anywhere in string. loc1 and loc2 get the start
 * and the end of the match. */
int
step(const char *string, const char *expbuf)
{
    regex_t   *re = regexp_get(expbuf);
    regmatch_t m;
    if (!re || regexec(re, string, 1, &m, 0) != 0)
        return 0;
    loc1 = (char *)string + m.rm_so;
    loc2 = (char *)string + m.rm_eo;
    return 1;
}

/* Find the expression at the start of string. loc2 gets the end of the
 * match. */
int
advance(const char *string, const char *expbuf)
{
    regex_t   *re = regexp_get(expbuf);
    regmatch_t m;
    if (!re || regexec(re, string, 1, &m, 0) != 0 || m.rm_so != 0)
        return 0;
    loc2 = (char *)string + m.rm_eo;
    return 1;
}

static regex_t re_bsd;
static int     re_bsd_ok;

/* Compile the expression s for re_exec. A NULL or empty s keeps the last
 * expression. Returns NULL, or an error message. */
char *
re_comp(const char *s)
{
    if (!s || !*s)
        return re_bsd_ok ? NULL : (char *)"no previous regular expression";
    if (re_bsd_ok)
        regfree(&re_bsd);
    re_bsd_ok = regcomp(&re_bsd, s, REG_NOSUB) == 0;
    return re_bsd_ok ? NULL : (char *)"bad regular expression";
}

/* Return 1 if s matches the expression of re_comp, 0 if not, or -1 if
 * there is no expression. */
int
re_exec(const char *s)
{
    if (!re_bsd_ok)
        return -1;
    return regexec(&re_bsd, s, 0, NULL, 0) == 0;
}

/* Join the strings (ended by a NULL argument) and compile them. The
 * result, from malloc, holds a regex_t. */
char *
regcmp(const char *s, ...)
{
    va_list     ap;
    size_t      len = 0;
    const char *p;
    char       *text, *out;
    regex_t    *re;

    va_start(ap, s);
    for (p = s; p; p = va_arg(ap, const char *))
        len += strlen(p);
    va_end(ap);
    text = malloc(len + 1);
    if (!text)
        return NULL;
    text[0] = '\0';
    va_start(ap, s);
    for (p = s; p; p = va_arg(ap, const char *))
        strcat(text, p);
    va_end(ap);
    out = malloc(sizeof(regex_t));
    re = (regex_t *)out;
    if (!out || regcomp(re, text, REG_EXTENDED) != 0) {
        free(out);
        free(text);
        return NULL;
    }
    free(text);
    return out;
}

/* Match subject with the expression of regcmp. Returns the end of the
 * match, or NULL. __loc1 gets the start. The extra arguments of the
 * System V form, for the ($n) parts, are not used. */
char *
regex(const char *re, const char *subject, ...)
{
    regmatch_t m;
    if (regexec((const regex_t *)re, subject, 1, &m, 0) != 0)
        return NULL;
    __loc1 = (char *)subject + m.rm_so;
    return (char *)subject + m.rm_eo;
}
