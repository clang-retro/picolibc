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

/*
 * opendir and readdir on the original Xbox: NtQueryDirectoryFile gives
 * the entries of a directory, one at a time.
 */

#include "local-xbox.h"
#include <dirent.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

struct xbox_dir {
    DIR           dir;
    __xbox_handle handle;
    int           restart; /* the next query starts again at the first entry */
    union {
        struct __xbox_dir_info info;
        char                   buf[sizeof(struct __xbox_dir_info) + NAME_MAX + 1];
    } u;
};

DIR *
opendir(const char *path)
{
    char                            buf[PATH_MAX + 8];
    struct __xbox_string            name;
    struct __xbox_object_attributes attr;
    struct __xbox_io_status         iosb;
    __xbox_handle                   h;
    if (__xbox_path(path, buf, sizeof(buf), &name) < 0)
        return NULL;
    __xbox_init_object(&attr, &name);
    __xbox_status s = NtCreateFile(&h, __XBOX_FILE_LIST_DIRECTORY | __XBOX_SYNCHRONIZE, &attr,
                                   &iosb, NULL, 0, __XBOX_SHARE_ALL, __XBOX_FILE_OPEN,
                                   __XBOX_FILE_DIRECTORY_FILE | __XBOX_FILE_SYNC_IO);
    if (!__XBOX_SUCCESS(s)) {
        __xbox_error(s);
        return NULL;
    }
    struct xbox_dir *x = malloc(sizeof(*x));
    if (x == NULL) {
        NtClose(h);
        return NULL;
    }
    memset(&x->dir, 0, sizeof(x->dir));
    x->dir.fd = -1;
    x->handle = h;
    x->restart = 1;
    return &x->dir;
}

struct dirent *
readdir(DIR *d)
{
    struct xbox_dir        *x = (struct xbox_dir *)d;
    struct __xbox_io_status iosb;
    __xbox_status s = NtQueryDirectoryFile(x->handle, NULL, NULL, NULL, &iosb, &x->u.info,
                                           sizeof(x->u.buf) - 1, __XBOX_FILE_DIRECTORY_INFO,
                                           NULL, x->restart);
    x->restart = 0;
    if (!__XBOX_SUCCESS(s)) {
        /* The end of the directory is not an error. */
        if (s != __XBOX_STATUS_NO_MORE_FILES && s != __XBOX_STATUS_NO_SUCH_FILE)
            __xbox_error(s);
        return NULL;
    }
    struct dirent *e = &d->dirent;
    size_t         n = x->u.info.name_length;
    if (n > sizeof(e->d_name) - 1)
        n = sizeof(e->d_name) - 1;
    memcpy(e->d_name, x->u.info.name, n);
    e->d_name[n] = '\0';
    e->d_ino = 0;
    e->d_type = (x->u.info.attributes & __XBOX_ATTR_DIRECTORY) ? DT_DIR : DT_REG;
    d->offset++;
    return e;
}

void
rewinddir(DIR *d)
{
    d->offset = 0;
    ((struct xbox_dir *)d)->restart = 1;
}

int
closedir(DIR *d)
{
    struct xbox_dir *x = (struct xbox_dir *)d;
    NtClose(x->handle);
    free(x);
    return 0;
}

int
dirfd(DIR *d)
{
    (void)d;
    errno = ENOTSUP;
    return -1;
}

DIR *
fdopendir(int fd)
{
    (void)fd;
    errno = ENOSYS;
    return NULL;
}
