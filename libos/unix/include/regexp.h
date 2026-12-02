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

#ifndef _REGEXP_H_
#define _REGEXP_H_

#include <sys/cdefs.h>

/*
 * The old System V regular expressions. Before the #include line, the
 * program defines INIT, GETC(), PEEKC(), UNGETC(c), RETURN(p) and
 * ERROR(n). compile() reads the expression with these macros. It keeps
 * a compiled basic regular expression in expbuf.
 */

_BEGIN_STD_C

extern char *loc1; /* the start of the match of step */
extern char *loc2; /* the end of the match */
extern char *locs; /* advance stops at this address */

int          step(const char *, const char *);
int          advance(const char *, const char *);

/* Store the expression text in expbuf, and compile it. Returns 0 on
 * success, or an error number for ERROR(). */
int          __regexp_compile(char *expbuf, const char *endbuf);

#if defined(INIT) && defined(GETC) && defined(RETURN) && defined(ERROR)
/* Read the expression up to the character eof, and compile it into
 * expbuf. */
static __attribute__((__unused__)) char *
compile(char *instring, char *expbuf, const char *endbuf, int eof)
{
    INIT char *p = expbuf;
    int        c, e;

    (void)instring;
    while ((c = GETC()) != eof && c != '\0' && c != '\n') {
        if (p + 1 >= endbuf)
            ERROR(50);
        if (c == '\\') {
            int d = GETC();
            if (d == eof) {
                c = d;
            } else {
                *p++ = '\\';
                if (p + 1 >= endbuf)
                    ERROR(50);
                c = d;
            }
        }
        *p++ = (char)c;
    }
    if (c != eof)
        UNGETC(c);
    *p = '\0';
    e = __regexp_compile(expbuf, endbuf);
    if (e)
        ERROR(e);
    RETURN(p + 1);
}
#endif

_END_STD_C

#endif /* _REGEXP_H_ */
