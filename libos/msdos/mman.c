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
 * Memory maps of DOS. DOS has no paging, so a map is a block of memory
 * from malloc:
 * - MAP_ANONYMOUS: zeroed memory.
 * - A file: the bytes of the file are read into the block. With
 *   MAP_SHARED and PROT_WRITE, msync and munmap write the block back to
 *   the file.
 * Two MAP_SHARED maps of one shm_open object at the same offset give the
 * same block, so the threads and the signal handlers share it. Other maps
 * of one file are separate copies. mprotect, mlock and the related calls
 * succeed; on 32-bit DOS, mlock locks the memory with DPMI.
 */

#include "local-msdos.h"
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __DPMI__
#include <dpmi.h>
#endif

struct map {
    struct map *next;
    char       *addr;
    size_t      len;
    int         fd; /* a copy of the descriptor, or -1 */
    off_t       off;
    int         prot, flags;
    int         refs;
    long        key; /* the shm_open object, or -1 */
};

static struct map *maps;

/* The shm_open objects: descriptor and key, so mmap can find them. */
#define SHM_FDS 16
static struct {
    int  fd;
    long key;
} shm_fds[SHM_FDS];
static int shm_fds_init;

/* The key of the shm_open object of fd, or -1. */
static long
shm_key(int fd)
{
    int i;
    for (i = 0; i < SHM_FDS && shm_fds_init; i++)
        if (shm_fds[i].fd == fd)
            return shm_fds[i].key;
    return -1;
}

/* Find the map that holds addr. */
static struct map **
map_find(const void *addr)
{
    struct map **p;
    for (p = &maps; *p; p = &(*p)->next)
        if ((const char *)addr >= (*p)->addr && (const char *)addr < (*p)->addr + (*p)->len)
            return p;
    return NULL;
}

/* Write a shared map back to its file. */
static int
map_write(struct map *m)
{
    if (m->fd < 0 || !(m->flags & MAP_SHARED) || !(m->prot & PROT_WRITE))
        return 0;
    return pwrite(m->fd, m->addr, m->len, m->off) < 0 ? -1 : 0;
}

/* Map len bytes of fd at off, or zeroed memory. */
void *
mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
    struct map *m;
    long        key = -1;

    if (len == 0 || !(flags & (MAP_SHARED | MAP_PRIVATE)) || off < 0) {
        errno = EINVAL;
        return MAP_FAILED;
    }
    if (flags & MAP_FIXED) {
        struct map **p = map_find(addr);
        if (!p || (char *)addr + len > (*p)->addr + (*p)->len) {
            errno = ENOTSUP;
            return MAP_FAILED;
        }
    }
    if (!(flags & MAP_ANONYMOUS)) {
        key = shm_key(fd);
        if (key >= 0 && (flags & MAP_SHARED)) {
            for (m = maps; m; m = m->next)
                if (m->key == key && m->off == off && m->len >= len) {
                    m->refs++;
                    return m->addr;
                }
        }
    }
    m = calloc(1, sizeof(*m));
    if (!m) {
        errno = ENOMEM;
        return MAP_FAILED;
    }
    m->addr = (flags & MAP_FIXED) ? addr : calloc(1, len);
    if (!m->addr) {
        free(m);
        errno = ENOMEM;
        return MAP_FAILED;
    }
    m->len = len;
    m->fd = -1;
    m->off = off;
    m->prot = prot;
    m->flags = flags;
    m->refs = 1;
    m->key = key;
    if (!(flags & MAP_ANONYMOUS)) {
        ssize_t n = pread(fd, m->addr, len, off);
        if (n < 0) {
            if (!(flags & MAP_FIXED))
                free(m->addr);
            free(m);
            errno = errno == ESPIPE ? ENODEV : errno;
            return MAP_FAILED;
        }
        if ((flags & MAP_SHARED) && (prot & PROT_WRITE)) {
            m->fd = dup(fd);
            if (m->fd < 0) {
                if (!(flags & MAP_FIXED))
                    free(m->addr);
                free(m);
                return MAP_FAILED;
            }
        }
    }
    if (flags & MAP_FIXED) {
        /* The new map is part of a block that is already there. */
        m->refs = 0;
        free(m);
        return addr;
    }
    m->next = maps;
    maps = m;
    return m->addr;
}

/* Remove a map. A shared map of a file is written back first. */
int
munmap(void *addr, size_t len)
{
    struct map **p = map_find(addr), *m;
    (void)len;
    if (!p) {
        errno = EINVAL;
        return -1;
    }
    m = *p;
    if (--m->refs > 0)
        return 0;
    map_write(m);
    *p = m->next;
    if (m->fd >= 0)
        close(m->fd);
    free(m->addr);
    free(m);
    return 0;
}

/* Write a shared map back to its file. */
int
msync(void *addr, size_t len, int flags)
{
    struct map **p = map_find(addr);
    (void)len;
    if (!p || (flags & MS_ASYNC && flags & MS_SYNC)) {
        errno = p ? EINVAL : ENOMEM;
        return -1;
    }
    if (map_write(*p) < 0)
        return -1;
    if ((*p)->fd >= 0 && (flags & MS_SYNC))
        fsync((*p)->fd);
    return 0;
}

/* Change the protection of a map. DOS has no page protection: keep the
 * value, so that munmap writes back a map that became writable. */
int
mprotect(void *addr, size_t len, int prot)
{
    struct map **p = map_find(addr);
    (void)len;
    if (p)
        (*p)->prot = prot;
    return 0;
}

#ifdef __DPMI__
/* Lock or unlock memory with DPMI (functions 0600h and 0601h), so that a
 * DPMI host with virtual memory does not swap it out. */
static int
dpmi_lock(const void *addr, size_t len, int lock)
{
    __dpmi_meminfo mi;
    unsigned long  base = 0;
    unsigned short ds;
    __asm__("movw %%ds, %0" : "=r"(ds));
    __dpmi_get_segment_base_address(ds, &base);
    mi.address = base + (unsigned long)(uintptr_t)addr;
    mi.size = len;
    if ((lock ? __dpmi_lock_linear_region(&mi) : __dpmi_unlock_linear_region(&mi)) < 0) {
        errno = EAGAIN;
        return -1;
    }
    return 0;
}
#endif

/* Keep memory in RAM. */
int
mlock(const void *addr, size_t len)
{
#ifdef __DPMI__
    return dpmi_lock(addr, len, 1);
#else
    (void)addr;
    (void)len;
    return 0;
#endif
}

/* Let memory be swapped again. */
int
munlock(const void *addr, size_t len)
{
#ifdef __DPMI__
    return dpmi_lock(addr, len, 0);
#else
    (void)addr;
    (void)len;
    return 0;
#endif
}

/* Keep all memory in RAM. DOS and DOS/32A without a host of virtual
 * memory do not swap, so this succeeds. */
int
mlockall(int flags)
{
    if (!(flags & (MCL_CURRENT | MCL_FUTURE))) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Let all memory be swapped again. */
int
munlockall(void)
{
    return 0;
}

/* The file of a shared memory object: SHMxxxxx.TMP in the directory of
 * TMP or TEMP (or the current directory), where xxxxx is a hash of the
 * name. Returns the hash, or -1. */
static long
shm_path(const char *name, char *buf, size_t size)
{
    const char   *dir = getenv("TMP");
    unsigned long h = 5381;
    if (!dir)
        dir = getenv("TEMP");
    if (!dir)
        dir = ".";
    if (strlen(name) > NAME_MAX) {
        errno = ENAMETOOLONG;
        return -1;
    }
    while (*name)
        h = h * 33 + (unsigned char)*name++;
    h &= 0xfffffUL;
    if ((size_t)snprintf(buf, size, "%s\\SHM%05lX.TMP", dir, h) >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return (long)h;
}

/* Open or make a shared memory object. */
int
shm_open(const char *name, int oflag, mode_t mode)
{
    char path[PATH_MAX];
    long key = shm_path(name, path, sizeof(path));
    int  fd, i;
    if (key < 0)
        return -1;
    fd = open(path, oflag | O_BINARY, mode);
    if (fd < 0)
        return -1;
    if (!shm_fds_init) {
        for (i = 0; i < SHM_FDS; i++)
            shm_fds[i].fd = -1;
        shm_fds_init = 1;
    }
    for (i = 0; i < SHM_FDS; i++) {
        if (shm_fds[i].fd < 0 || fcntl(shm_fds[i].fd, F_GETFD) < 0) {
            shm_fds[i].fd = fd;
            shm_fds[i].key = key;
            break;
        }
    }
    return fd;
}

/* Remove a shared memory object. */
int
shm_unlink(const char *name)
{
    char path[PATH_MAX];
    if (shm_path(name, path, sizeof(path)) < 0)
        return -1;
    return unlink(path);
}
