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

#define _GNU_SOURCE
#define _DEFAULT_SOURCE
#include "unix-dirent.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Directory streams. Each OS layer reads raw kernel entries into the
 * buffer with __unix_getdents and decodes one entry with __unix_dirent.
 * telldir gives the seek position of the buffer times 512, plus the
 * offset of the next entry in the buffer.
 */

#define DIR_SHIFT 9 /* the buffer holds 512 bytes */

/* Make a directory stream for the open directory fd. */
DIR *
fdopendir(int fd)
{
    struct stat st;
    DIR        *dir;

    if (fstat(fd, &st) < 0)
        return NULL;
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return NULL;
    }
    dir = calloc(1, sizeof(DIR));
    if (!dir)
        return NULL;
    dir->fd = fd;
    return dir;
}

/* Open the directory name and make a stream for it. */
DIR *
opendir(const char *name)
{
    DIR *dir;
    int  fd = open(name, O_RDONLY);
    if (fd < 0)
        return NULL;
    dir = fdopendir(fd);
    if (!dir) {
        int e = errno;
        close(fd);
        errno = e;
        return NULL;
    }
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return dir;
}

/* Free the stream and close its file descriptor. */
int
closedir(DIR *dir)
{
    int r = close(dir->fd);
    free(dir);
    return r;
}

/* Free the stream and return its file descriptor, which stays open. */
int
fdclosedir(DIR *dir)
{
    int fd = dir->fd;
    free(dir);
    return fd;
}

/* Return the file descriptor of the stream. */
int
dirfd(DIR *dir)
{
    return dir->fd;
}

/* Fill the buffer with the next kernel entries. Returns 0 at the end of
 * the directory, or -1 on error. */
static int
dir_fill(DIR *dir)
{
    ssize_t n;
    int     e = errno;
    /* The position is for telldir only. A kernel that cannot seek in a
     * directory must not leave its error in errno: the caller of readdir
     * reads errno to tell the end from an error. */
    dir->base = (long)lseek(dir->fd, 0, SEEK_CUR);
    errno = e;
    n = __unix_getdents(dir->fd, dir->buf, sizeof(dir->buf));
    if (n <= 0)
        return (int)n;
    dir->offset = 0;
    dir->count = (size_t)n;
    return 1;
}

/* Return the next entry, or NULL at the end of the directory. */
struct dirent *
readdir(DIR *dir)
{
    size_t len;
    for (;;) {
        if (dir->offset >= dir->count && dir_fill(dir) <= 0)
            return NULL;
        len = __unix_dirent(dir->buf + dir->offset, &dir->dirent);
        if (len == 0) {
            /* A bad entry: skip the rest of the buffer. */
            dir->offset = dir->count;
            continue;
        }
        dir->offset += len;
        /* An entry with inode 0 is a deleted entry on old file systems. */
        if (dir->dirent.d_ino != 0 || dir->dirent.d_name[0])
            return &dir->dirent;
    }
}

/* Copy the next entry into *entry. *result is NULL at the end. */
int
readdir_r(DIR * restrict dir, struct dirent * restrict entry, struct dirent ** restrict result)
{
    int            e = errno;
    struct dirent *d;
    errno = 0;
    d = readdir(dir);
    if (!d && errno) {
        int r = errno;
        errno = e;
        *result = NULL;
        return r;
    }
    errno = e;
    if (d) {
        *entry = *d;
        *result = entry;
    } else {
        *result = NULL;
    }
    return 0;
}

/* Go back to the first entry. */
void
rewinddir(DIR *dir)
{
    lseek(dir->fd, 0, SEEK_SET);
    dir->offset = dir->count = 0;
    dir->base = 0;
}

/* Return the position of the next entry. */
long
telldir(DIR *dir)
{
    if (dir->offset >= dir->count)
        return (long)lseek(dir->fd, 0, SEEK_CUR) << DIR_SHIFT;
    return (dir->base << DIR_SHIFT) | (long)dir->offset;
}

/* Go to a position that telldir gave. */
void
seekdir(DIR *dir, long pos)
{
    long base = pos >> DIR_SHIFT;
    long off = pos & ((1L << DIR_SHIFT) - 1);
    lseek(dir->fd, base, SEEK_SET);
    dir->offset = dir->count = 0;
    if (off && dir_fill(dir) > 0)
        dir->offset = (size_t)off;
}
