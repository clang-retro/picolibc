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

#include "local-cpm86.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* CP/M has no directories: a drive is the only directory, and its files
 * are those of the current user number. readdir() reads the names with
 * BDOS functions 17 and 18 (search first and next). Any other disk call
 * stops a search, so names are read ahead into the buffer of the DIR, a
 * batch at a time. A batch after the first searches again from the start
 * and skips the names already read.
 *
 * d->fd is the drive (1 to 16), d->base is the index of the first name in
 * the buffer, d->count is the number of names in it, and d->offset is the
 * index of the next name to give. */

#define NAME_LEN  11
#define BATCH_MAX (sizeof(((DIR *)0)->buf) / NAME_LEN)

/* Read the names from index d->base on into the buffer. */
static void
read_batch(DIR *d)
{
    struct __cpm_fcb fcb;
    uint8_t          dma[__CPM_RECORD];
    memset(&fcb, 0, sizeof(fcb));
    fcb.dr = (uint8_t)d->fd;
    memset(fcb.name, '?', NAME_LEN);
    __cpm_bdos(BDOS_SET_DMA, __CPM_PTR(dma));
    long   skip = d->base;
    size_t n = 0;
    for (uint8_t i = (uint8_t)__cpm_bdos(BDOS_SEARCH_FIRST, __CPM_PTR(&fcb));
         i != 0xff && n < BATCH_MAX; i = (uint8_t)__cpm_bdos(BDOS_SEARCH_NEXT, 0)) {
        if (skip > 0) {
            skip--;
            continue;
        }
        /* Each entry is 32 bytes: the user number, then the name. */
        memcpy(d->buf + n * NAME_LEN, dma + 32 * (i & 3) + 1, NAME_LEN);
        n++;
    }
    d->count = n;
}

/* Open the directory of a drive: "", ".", "B:" or "B:/". */
DIR *
opendir(const char *path)
{
    int drive = __cpm_drive_path(path);
    if (drive < 0) {
        struct stat st;
        errno = stat(path, &st) == 0 ? ENOTDIR : ENOENT;
        return NULL;
    }
    DIR *d = malloc(sizeof(DIR));
    if (d == NULL)
        return NULL;
    d->fd = drive ? drive : __cpm_current_drive();
    d->offset = 0;
    d->base = 0;
    read_batch(d);
    return d;
}

/* Give the next file name, or NULL at the end. */
struct dirent *
readdir(DIR *d)
{
    size_t i = d->offset - (size_t)d->base;
    if (i >= d->count) {
        /* A batch that is not full was the last one. */
        if (d->count < BATCH_MAX)
            return NULL;
        d->base += (long)d->count;
        read_batch(d);
        i = 0;
        if (d->count == 0)
            return NULL;
    }
    struct dirent *e = &d->dirent;
    e->d_ino = 0;
    e->d_type = DT_REG;
    __cpm_fcb_name(e->d_name, d->buf + i * NAME_LEN);
    d->offset++;
    return e;
}

/* Go back to the first name. */
void
rewinddir(DIR *d)
{
    d->offset = 0;
    d->base = 0;
    read_batch(d);
}

/* Free the DIR. */
int
closedir(DIR *d)
{
    free(d);
    return 0;
}

/* A DIR has no file descriptor. */
int
dirfd(DIR *d)
{
    (void)d;
    errno = ENOTSUP;
    return -1;
}

/* Directories can't be opened as files. */
DIR *
fdopendir(int fd)
{
    (void)fd;
    errno = ENOSYS;
    return NULL;
}

/* The position of the next name: the number of names read. */
long
telldir(DIR *d)
{
    return (long)d->offset;
}

/* Go to a position that telldir() gave. */
void
seekdir(DIR *d, long loc)
{
    d->offset = 0;
    d->base = loc;
    read_batch(d);
    d->offset = (size_t)loc;
}
