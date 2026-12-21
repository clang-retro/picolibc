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

#include "local-xbox.h"
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <unistd.h>

/*
 * Paths. The kernel knows object names such as
 * \Device\Harddisk0\Partition1\file. At startup the layer makes the
 * drive letters that programs use:
 *   D:  the directory of the XBE (as XeImageFileName gives it)
 *   E:  \Device\Harddisk0\Partition1, the data partition of the disk
 * A path "X:\a\b" goes to \??\X:\a\b. Paths can use / or \, "." and
 * "..". A path with no drive is relative to the current directory, which
 * is D:\ at startup. Paths that start with \Device\ or \??\ go to the
 * kernel as they are.
 */

#define PATH_SIZE 520

static char cwd[PATH_SIZE] = "D:\\";

/* Make the symbolic link \??\LETTER: to TARGET (LEN bytes). */
static void
make_drive(char letter, const char *target, size_t len)
{
    char                 link_buf[] = "\\??\\X:";
    struct __xbox_string link = { 6, 7, link_buf };
    struct __xbox_string dev = { (unsigned short)len, (unsigned short)len, (char *)target };
    link_buf[4] = letter;
    IoDeleteSymbolicLink(&link);
    IoCreateSymbolicLink(&link, &dev);
}

/* Make the drive letters D: and E:. */
void
__xbox_init_drives(void)
{
    static const char data[] = "\\Device\\Harddisk0\\Partition1";
    size_t            len = XeImageFileName.length;
    const char       *name = XeImageFileName.buffer;
    while (len > 0 && name[len - 1] != '\\')
        len--;
    if (len > 1)
        make_drive('D', name, len - 1);
    make_drive('E', data, sizeof(data) - 1);
}

/* Append the components of PATH to BUF (which holds N bytes, from a
 * root), resolving "." and "..". Return the new length, or -1. */
static int
append_components(char *buf, int n, int root, const char *path)
{
    while (*path) {
        while (*path == '/' || *path == '\\')
            path++;
        if (!*path)
            break;
        const char *end = path;
        while (*end && *end != '/' && *end != '\\')
            end++;
        int len = (int)(end - path);
        if (len == 1 && path[0] == '.') {
            /* Nothing. */
        } else if (len == 2 && path[0] == '.' && path[1] == '.') {
            while (n > root && buf[n - 1] != '\\')
                n--;
            if (n > root)
                n--;
        } else {
            if (n + 1 + len >= PATH_SIZE)
                return -1;
            if (buf[n - 1] != '\\')
                buf[n++] = '\\';
            memcpy(buf + n, path, len);
            n += len;
        }
        path = end;
    }
    buf[n] = '\0';
    return n;
}

/* Turn the DOS-style path PATH ("D:\a" or "a\b") into a full DOS-style
 * path in BUF, such as "D:\a\b". Return its length, or -1. */
static int
full_path(const char *path, char *buf)
{
    int n;
    if (path[0] && path[1] == ':') {
        buf[0] = path[0] >= 'a' && path[0] <= 'z' ? path[0] - 32 : path[0];
        buf[1] = ':';
        buf[2] = '\\';
        n = 3;
        path += 2;
    } else if (path[0] == '/' || path[0] == '\\') {
        memcpy(buf, cwd, 3);
        n = 3;
    } else {
        n = (int)strlen(cwd);
        memcpy(buf, cwd, n + 1);
    }
    buf[n] = '\0';
    n = append_components(buf, n, 3, path);
    /* Keep the \ of the root. */
    if (n == 2) {
        buf[2] = '\\';
        buf[3] = '\0';
        n = 3;
    }
    return n;
}

/*
 * Put the kernel object name for PATH in BUF (SIZE bytes) and fill NAME
 * to point at it. Return 0, or -1 with errno set.
 */
int
__xbox_path(const char *path, char *buf, size_t size, struct __xbox_string *name)
{
    size_t n;
    if (!path || !*path) {
        errno = ENOENT;
        return -1;
    }
    if (!strncmp(path, "\\Device\\", 8) || !strncmp(path, "\\??\\", 4)) {
        n = strlen(path);
        if (n >= size) {
            errno = ENAMETOOLONG;
            return -1;
        }
        memcpy(buf, path, n + 1);
    } else {
        char full[PATH_SIZE];
        int  k = full_path(path, full);
        if (k < 0 || (size_t)k + 4 >= size) {
            errno = ENAMETOOLONG;
            return -1;
        }
        memcpy(buf, "\\??\\", 4);
        memcpy(buf + 4, full, (size_t)k + 1);
        n = (size_t)k + 4;
    }
    for (size_t i = 0; i < n; i++)
        if (buf[i] == '/')
            buf[i] = '\\';
    name->length = (unsigned short)n;
    name->maximum_length = (unsigned short)(n + 1);
    name->buffer = buf;
    return 0;
}

/* Fill the object attributes ATTR for the name NAME. */
void
__xbox_init_object(struct __xbox_object_attributes *attr, struct __xbox_string *name)
{
    attr->root_directory = NULL;
    attr->object_name = name;
    attr->attributes = __XBOX_OBJ_CASE_INSENSITIVE;
}

/* Open PATH with NtCreateFile. Return the status. */
static __xbox_status
open_path(const char *path, __xbox_handle *h, __xbox_ulong access, __xbox_ulong disposition,
          __xbox_ulong options, __xbox_ulong attributes, int *err)
{
    char                            buf[PATH_SIZE + 8];
    struct __xbox_string            name;
    struct __xbox_object_attributes attr;
    struct __xbox_io_status         iosb;
    if (__xbox_path(path, buf, sizeof(buf), &name) < 0) {
        *err = 1;
        return 0;
    }
    *err = 0;
    __xbox_init_object(&attr, &name);
    return NtCreateFile(h, access | __XBOX_SYNCHRONIZE, &attr, &iosb, NULL, attributes,
                        __XBOX_SHARE_ALL, disposition, options | __XBOX_FILE_SYNC_IO);
}

int
open(const char *path, int flags, ...)
{
    mode_t mode = 0666;
    if (flags & O_CREAT) {
        va_list ap;
        va_start(ap, flags);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    __xbox_ulong access = __XBOX_FILE_READ_ATTRIBUTES;
    switch (flags & O_ACCMODE) {
    case O_RDONLY:
        access |= __XBOX_GENERIC_READ;
        break;
    case O_WRONLY:
        access |= __XBOX_GENERIC_WRITE;
        break;
    default:
        access |= __XBOX_GENERIC_READ | __XBOX_GENERIC_WRITE;
        break;
    }
    __xbox_ulong disposition;
    if ((flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL))
        disposition = __XBOX_FILE_CREATE;
    else if ((flags & (O_CREAT | O_TRUNC)) == (O_CREAT | O_TRUNC))
        disposition = __XBOX_FILE_OVERWRITE_IF;
    else if (flags & O_CREAT)
        disposition = __XBOX_FILE_OPEN_IF;
    else if (flags & O_TRUNC)
        disposition = __XBOX_FILE_OVERWRITE;
    else
        disposition = __XBOX_FILE_OPEN;
    int          fdflags = (flags & O_APPEND) ? __XBOX_FD_APPEND : 0;
    __xbox_ulong options = __XBOX_FILE_NON_DIRECTORY;
#ifdef O_DIRECTORY
    if (flags & O_DIRECTORY) {
        options = __XBOX_FILE_DIRECTORY_FILE;
        access = __XBOX_FILE_LIST_DIRECTORY | __XBOX_FILE_READ_ATTRIBUTES;
        fdflags |= __XBOX_FD_DIR;
    }
#endif
    __xbox_ulong  attributes = (mode & 0222) ? __XBOX_ATTR_NORMAL : __XBOX_ATTR_READONLY;
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, access, disposition, options, attributes, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    int fd = __xbox_new_fd(h, fdflags);
    if (fd < 0)
        NtClose(h);
    return fd;
}

/* Fill ST from the attributes, size and times of a file. */
static void
fill(struct stat *st, const struct __xbox_network_open_info *info)
{
    memset(st, 0, sizeof(*st));
    if (info->file_attributes & __XBOX_ATTR_DIRECTORY)
        st->st_mode = S_IFDIR | 0777;
    else
        st->st_mode = S_IFREG | 0666;
    if (info->file_attributes & __XBOX_ATTR_READONLY)
        st->st_mode &= ~0222;
    st->st_nlink = 1;
    st->st_size = (off_t)info->end_of_file;
    st->st_blksize = 16384;
    st->st_blocks = (blkcnt_t)((info->allocation_size + 511) / 512);
    long ns;
    st->st_mtim.tv_sec = __xbox_unix_seconds(info->last_write_time, &ns);
    st->st_mtim.tv_nsec = ns;
    st->st_atim.tv_sec = __xbox_unix_seconds(info->last_access_time, &ns);
    st->st_atim.tv_nsec = ns;
    st->st_ctim.tv_sec = __xbox_unix_seconds(info->change_time, &ns);
    st->st_ctim.tv_nsec = ns;
}

int
stat(const char *path, struct stat *st)
{
    char                            buf[PATH_SIZE + 8];
    struct __xbox_string            name;
    struct __xbox_object_attributes attr;
    struct __xbox_network_open_info info;
    if (__xbox_path(path, buf, sizeof(buf), &name) < 0)
        return -1;
    __xbox_init_object(&attr, &name);
    __xbox_status s = NtQueryFullAttributesFile(&attr, &info);
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    fill(st, &info);
    return 0;
}

int
lstat(const char *path, struct stat *st)
{
    return stat(path, st);
}

int
fstat(int fd, struct stat *st)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    if (f->flags & __XBOX_FD_CONSOLE) {
        memset(st, 0, sizeof(*st));
        st->st_mode = S_IFCHR | 0666;
        st->st_nlink = 1;
        return 0;
    }
    struct __xbox_io_status         iosb;
    struct __xbox_network_open_info info;
    __xbox_status s = NtQueryInformationFile(f->handle, &iosb, &info, sizeof(info),
                                             __XBOX_FILE_NETWORK_OPEN_INFO);
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    fill(st, &info);
    return 0;
}

int
access(const char *path, int mode)
{
    struct stat st;
    if (stat(path, &st) < 0)
        return -1;
    if ((mode & W_OK) && !(st.st_mode & 0200)) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

/* Delete PATH, a directory if DIR is not 0, else a file. */
static int
delete_path(const char *path, int dir)
{
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_DELETE, __XBOX_FILE_OPEN,
                                dir ? __XBOX_FILE_DIRECTORY_FILE | __XBOX_FILE_BACKUP_INTENT
                                    : __XBOX_FILE_NON_DIRECTORY,
                                0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    struct __xbox_io_status iosb;
    unsigned char           del = 1;
    s = NtSetInformationFile(h, &iosb, &del, sizeof(del), __XBOX_FILE_DISPOSITION_INFO);
    NtClose(h);
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

int
unlink(const char *path)
{
    return delete_path(path, 0);
}

int
rmdir(const char *path)
{
    return delete_path(path, 1);
}

int
mkdir(const char *path, mode_t mode)
{
    (void)mode;
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_FILE_LIST_DIRECTORY, __XBOX_FILE_CREATE,
                                __XBOX_FILE_DIRECTORY_FILE, __XBOX_ATTR_NORMAL, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    NtClose(h);
    return 0;
}

int
rename(const char *from, const char *to)
{
    char                      buf[PATH_SIZE + 8];
    struct __xbox_rename_info info;
    if (__xbox_path(to, buf, sizeof(buf), &info.file_name) < 0)
        return -1;
    __xbox_handle h;
    int           err;
    __xbox_status s
        = open_path(from, &h, __XBOX_DELETE, __XBOX_FILE_OPEN, __XBOX_FILE_BACKUP_INTENT, 0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    struct __xbox_io_status iosb;
    info.replace_if_exists = 1;
    info.root_directory = NULL;
    s = NtSetInformationFile(h, &iosb, &info, sizeof(info), __XBOX_FILE_RENAME_INFO);
    NtClose(h);
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

char *
getcwd(char *buf, size_t size)
{
    size_t n = strlen(cwd);
    if (!buf) {
        errno = EINVAL;
        return NULL;
    }
    if (size <= n) {
        errno = ERANGE;
        return NULL;
    }
    memcpy(buf, cwd, n + 1);
    return buf;
}

int
chdir(const char *path)
{
    char full[PATH_SIZE];
    if (!path || !*path || full_path(path, full) < 0) {
        errno = ENOENT;
        return -1;
    }
    struct stat st;
    if (stat(full, &st) < 0)
        return -1;
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return -1;
    }
    strcpy(cwd, full);
    return 0;
}

/* Set the read-only attribute of the open file H from MODE. Times of 0 in
 * FileBasicInformation stay as they are. */
static int
set_mode(__xbox_handle h, mode_t mode)
{
    struct __xbox_basic_info info = { 0 };
    struct __xbox_io_status  iosb;
    info.file_attributes = (mode & 0222) ? __XBOX_ATTR_NORMAL : __XBOX_ATTR_READONLY;
    __xbox_status s = NtSetInformationFile(h, &iosb, &info, sizeof(info), __XBOX_FILE_BASIC_INFO);
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

/* The Xbox file systems have only a read-only attribute: a mode without
 * write permission sets it, and other modes clear it. */
int
chmod(const char *path, mode_t mode)
{
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_FILE_WRITE_ATTRIBUTES, __XBOX_FILE_OPEN,
                                __XBOX_FILE_BACKUP_INTENT, 0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    int r = set_mode(h, mode);
    NtClose(h);
    return r;
}

int
fchmod(int fd, mode_t mode)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    return set_mode(f->handle, mode);
}

/* Set the size of the open file H. */
static int
set_size(__xbox_handle h, off_t length)
{
    int64_t                 size = length;
    struct __xbox_io_status iosb;
    if (length < 0) {
        errno = EINVAL;
        return -1;
    }
    __xbox_status s
        = NtSetInformationFile(h, &iosb, &size, sizeof(size), __XBOX_FILE_END_OF_FILE_INFO);
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

int
ftruncate(int fd, off_t length)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    return set_size(f->handle, length);
}

int
truncate(const char *path, off_t length)
{
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_GENERIC_WRITE, __XBOX_FILE_OPEN,
                                __XBOX_FILE_NON_DIRECTORY, 0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    int r = set_size(h, length);
    NtClose(h);
    return r;
}

/* The full name of a file that exists, such as "E:\a\b". With RESOLVED
 * NULL, the name goes in a block from malloc. The Xbox file systems have
 * no links, so the full name is the real name. */
char *
realpath(const char * restrict path, char * restrict resolved)
{
    char        full[PATH_SIZE];
    struct stat st;
    if (!path || !*path) {
        errno = ENOENT;
        return NULL;
    }
    int n = full_path(path, full);
    if (n < 0 || n >= PATH_MAX) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    if (stat(full, &st) < 0)
        return NULL;
    if (resolved == NULL) {
        resolved = malloc((size_t)n + 1);
        if (resolved == NULL)
            return NULL;
    }
    memcpy(resolved, full, (size_t)n + 1);
    return resolved;
}

/* The Xbox file systems (FATX) have no hard or symbolic links. */
int
link(const char *old, const char *new)
{
    (void)old;
    (void)new;
    errno = ENOSYS;
    return -1;
}

int
symlink(const char *target, const char *path)
{
    (void)target;
    (void)path;
    errno = ENOSYS;
    return -1;
}

/* Every path that exists is not a symbolic link. */
ssize_t
readlink(const char * restrict path, char * restrict buf, size_t size)
{
    (void)path;
    (void)buf;
    (void)size;
    errno = EINVAL;
    return -1;
}

int
fchmodat(int dirfd, const char *path, mode_t mode, int flags)
{
    (void)flags;
    if (dirfd != AT_FDCWD && path[0] != '/' && path[0] != '\\' && !(path[0] && path[1] == ':')) {
        errno = ENOSYS;
        return -1;
    }
    return chmod(path, mode);
}

/* A time as the NT time of the kernel: 100 ns units since 1601. */
static int64_t
nt_time(const struct timeval *tv)
{
    return ((int64_t)tv->tv_sec * 10000000 + tv->tv_usec * 10) + 116444736000000000LL;
}

/* Set the access and modification times (TIMES NULL: now). */
int
utimes(const char *path, const struct timeval times[2])
{
    struct timeval now[2];
    if (!times) {
        gettimeofday(&now[0], NULL);
        now[1] = now[0];
        times = now;
    }
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_FILE_WRITE_ATTRIBUTES, __XBOX_FILE_OPEN,
                                __XBOX_FILE_BACKUP_INTENT, 0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    struct __xbox_basic_info info = { 0 };
    struct __xbox_io_status  iosb;
    info.last_access_time = nt_time(&times[0]);
    info.last_write_time = nt_time(&times[1]);
    s = NtSetInformationFile(h, &iosb, &info, sizeof(info), __XBOX_FILE_BASIC_INFO);
    NtClose(h);
    return __XBOX_SUCCESS(s) ? 0 : __xbox_error(s);
}

/* The size of the volume of PATH. FATX names have at most 42 characters. */
int
statvfs(const char * restrict path, struct statvfs * restrict buf)
{
    __xbox_handle h;
    int           err;
    __xbox_status s = open_path(path, &h, __XBOX_FILE_READ_ATTRIBUTES, __XBOX_FILE_OPEN,
                                __XBOX_FILE_BACKUP_INTENT, 0, &err);
    if (err)
        return -1;
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    struct __xbox_fs_size_info info;
    struct __xbox_io_status    iosb;
    s = NtQueryVolumeInformationFile(h, &iosb, &info, sizeof(info), __XBOX_FS_SIZE_INFO);
    NtClose(h);
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    memset(buf, 0, sizeof(*buf));
    buf->f_bsize = buf->f_frsize = info.sectors_per_unit * info.bytes_per_sector;
    buf->f_blocks = (fsblkcnt_t)info.total_units;
    buf->f_bfree = buf->f_bavail = (fsblkcnt_t)info.available_units;
    buf->f_namemax = 42;
    return 0;
}
