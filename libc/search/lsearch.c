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

/* lfind and lsearch of POSIX: linear search in an array. */

#include <search.h>
#include <string.h>

/* Return the element of the *NELP elements of WIDTH bytes at BASE that
 * COMPAR finds equal to KEY (COMPAR returns 0), or NULL. */
void *
lfind(const void *key, const void *base, size_t *nelp, size_t width, __compar_fn_t compar)
{
    const char *p = base;
    for (size_t i = 0; i < *nelp; i++, p += width)
        if (compar(key, p) == 0)
            return (void *)p;
    return NULL;
}

/* As lfind, but when KEY is not there, copy it to the end of the array
 * (which must have room for it), add 1 to *NELP and return the copy. */
void *
lsearch(const void *key, void *base, size_t *nelp, size_t width, __compar_fn_t compar)
{
    void *p = lfind(key, base, nelp, width, compar);
    if (p)
        return p;
    p = (char *)base + *nelp * width;
    memcpy(p, key, width);
    ++*nelp;
    return p;
}
