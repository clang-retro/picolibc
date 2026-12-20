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
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

/* ftruncate() and truncate(). CP/M files are made of 128-byte records.
 * A file that gets longer gets zero bytes. A file that gets shorter keeps
 * the record that holds the new end, with Ctrl-Z after the end, which is
 * the end of a text file. CP/M-86 Plus and later remove the records after
 * it with BDOS function 99. CP/M-86 1.1 has no such function: there the
 * file is copied to a new file of the correct length. */

/* Fill bytes [from, to) of the file with c, a record at a time. */
static int
fill(struct __cpm_file *f, off_t from, off_t to, uint8_t c)
{
    while (from < to) {
        if (__cpm_load(f, (int32_t)(from / __CPM_RECORD)) < 0)
            return -1;
        size_t at = from % __CPM_RECORD;
        size_t n = __CPM_RECORD - at;
        if ((off_t)n > to - from)
            n = (size_t)(to - from);
        memset(f->buf + at, c, n);
        f->dirty = 1;
        from += n;
    }
    return __cpm_flush(f);
}

/* An FCB with only the drive and name of f, ready for BDOS calls. */
static void
name_of(struct __cpm_fcb *fcb, const struct __cpm_file *f)
{
    memset(fcb, 0, sizeof(*fcb));
    fcb->dr = f->fcb.dr;
    memcpy(fcb->name, f->fcb.name, 11);
}

/* Set the random record field of fcb. */
static void
set_record(struct __cpm_fcb *fcb, int32_t rec)
{
    fcb->r[0] = (uint8_t)rec;
    fcb->r[1] = (uint8_t)(rec >> 8);
    fcb->r[2] = (uint8_t)(rec >> 16);
}

/* Copy the first records of the file to a new file with its name, on
 * CP/M-86 1.1. The old file is renamed to NAME.$$$ first. */
static int
copy_shorter(struct __cpm_file *f, int32_t records)
{
    struct __cpm_fcb from, to;
    uint8_t          dma[__CPM_RECORD];
    name_of(&to, f);
    from = to;
    memcpy(from.type, "$$$", 3);
    __cpm_bdos(BDOS_DELETE, __CPM_PTR(&from));
    /* Rename: the new name goes at offset 16. */
    struct __cpm_fcb ren = to;
    uint8_t         *p = (uint8_t *)&ren;
    p[16] = 0;
    memcpy(p + 17, from.name, 11);
    if ((uint8_t)__cpm_bdos(BDOS_RENAME, __CPM_PTR(&ren)) == 0xff
        || (uint8_t)__cpm_bdos(BDOS_OPEN, __CPM_PTR(&from)) == 0xff
        || (uint8_t)__cpm_bdos(BDOS_MAKE, __CPM_PTR(&to)) == 0xff)
        goto fail;
    __cpm_bdos(BDOS_SET_DMA, __CPM_PTR(dma));
    for (int32_t rec = 0; rec < records; rec++) {
        set_record(&from, rec);
        set_record(&to, rec);
        uint8_t r = (uint8_t)__cpm_bdos(BDOS_READ_RANDOM, __CPM_PTR(&from));
        if (r == 1 || r == 4)
            memset(dma, 0, sizeof(dma));
        else if (r != 0)
            goto fail;
        if ((uint8_t)__cpm_bdos(BDOS_WRITE_RANDOM, __CPM_PTR(&to)) != 0)
            goto fail;
    }
    if ((uint8_t)__cpm_bdos(BDOS_CLOSE, __CPM_PTR(&to)) == 0xff)
        goto fail;
    __cpm_bdos(BDOS_DELETE, __CPM_PTR(&from));
    return 0;
fail:
    errno = EIO;
    return -1;
}

/* Make an open file len bytes long. */
int
ftruncate(int fd, off_t len)
{
    struct __cpm_file *f = __cpm_fd(fd);
    if (f == NULL)
        return -1;
    if (f->device != __CPM_DEV_NONE || len < 0 || len > 8 * 1024 * 1024L) {
        errno = EINVAL;
        return -1;
    }
    if (!(f->flags & __CPM_FD_WRITE)) {
        errno = EBADF;
        return -1;
    }
    if (len >= f->size) {
        if (fill(f, f->size, len, 0) < 0)
            return -1;
        f->size = len;
        return 0;
    }
    int32_t records = (int32_t)((len + __CPM_RECORD - 1) / __CPM_RECORD);
    int32_t old = (int32_t)((f->size + __CPM_RECORD - 1) / __CPM_RECORD);
    if (len % __CPM_RECORD && fill(f, len, (off_t)records * __CPM_RECORD, 0x1a) < 0)
        return -1;
    f->size = len;
    f->bufrec = -1;
    if (records == old)
        return 0;
    /* Close the file, take off the records after the end, and open it
     * again. */
    __cpm_bdos(BDOS_CLOSE, __CPM_PTR(&f->fcb));
    struct __cpm_fcb fcb;
    name_of(&fcb, f);
    int r = 0;
    if (records == 0) {
        __cpm_bdos(BDOS_DELETE, __CPM_PTR(&fcb));
        if ((uint8_t)__cpm_bdos(BDOS_MAKE, __CPM_PTR(&fcb)) == 0xff) {
            errno = ENOSPC;
            return -1;
        }
        __cpm_bdos(BDOS_CLOSE, __CPM_PTR(&fcb));
    } else if ((__cpm_version & 0xff) >= 0x30) {
        uint8_t dma[__CPM_RECORD];
        __cpm_bdos(BDOS_SET_DMA, __CPM_PTR(dma));
        set_record(&fcb, records - 1);
        if ((uint8_t)__cpm_bdos(BDOS_TRUNCATE, __CPM_PTR(&fcb)) == 0xff) {
            errno = EIO;
            r = -1;
        }
    } else {
        r = copy_shorter(f, records);
    }
    name_of(&fcb, f);
    if ((uint8_t)__cpm_bdos(BDOS_OPEN, __CPM_PTR(&fcb)) == 0xff) {
        errno = EIO;
        return -1;
    }
    f->fcb = fcb;
    f->fcb.cr = 0;
    return r;
}

/* Make a file len bytes long. */
int
truncate(const char *path, off_t len)
{
    int fd = open(path, O_WRONLY | O_BINARY);
    if (fd < 0)
        return -1;
    int r = ftruncate(fd, len);
    if (close(fd) < 0)
        r = -1;
    return r;
}
