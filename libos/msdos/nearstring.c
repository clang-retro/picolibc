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

/* The string functions of DOS compilers on default pointers: memicmp,
 * movedata, stricmp, strcmpi, strnicmp, strnset, strrev and strset. The
 * far ones (_fmemicmp and the others) are in farstring.c. */

#include "local-msdos.h"
#include <ctype.h>
#include <string.h>
#include <strings.h>

/* Compare N bytes of A and B. Upper and lower case letters are equal. */
int
memicmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a, *y = b;
    for (; n; n--, x++, y++) {
        int d = tolower(*x) - tolower(*y);
        if (d)
            return d;
    }
    return 0;
}

/* Copy N bytes from SRCSEG:SRCOFF to DSTSEG:DSTOFF. */
void
movedata(unsigned srcseg, unsigned srcoff, unsigned dstseg, unsigned dstoff, size_t n)
{
    _fmemmove((void __far *)(((uint32_t)(uint16_t)dstseg << 16) | (uint16_t)dstoff),
              (const void __far *)(((uint32_t)(uint16_t)srcseg << 16) | (uint16_t)srcoff), n);
}

/* Compare A and B. Upper and lower case letters are equal. */
int
stricmp(const char *a, const char *b)
{
    return strcasecmp(a, b);
}

/* Borland's name of stricmp. */
int
strcmpi(const char *a, const char *b)
{
    return strcasecmp(a, b);
}

/* Compare at most N characters of A and B, as stricmp does. */
int
strnicmp(const char *a, const char *b, size_t n)
{
    return strncasecmp(a, b, n);
}

/* Set the first N characters of S (at most its length) to C. */
char *
strnset(char *s, int c, size_t n)
{
    for (char *p = s; n && *p; n--)
        *p++ = (char)c;
    return s;
}

/* Reverse the characters of S. */
char *
strrev(char *s)
{
    size_t n = strlen(s);
    for (size_t i = 0; i < n / 2; i++) {
        char t = s[i];
        s[i] = s[n - 1 - i];
        s[n - 1 - i] = t;
    }
    return s;
}

/* Set all the characters of S to C. */
char *
strset(char *s, int c)
{
    for (char *p = s; *p; p++)
        *p = (char)c;
    return s;
}
