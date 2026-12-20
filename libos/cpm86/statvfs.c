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
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

/* The size and free space of a drive, from its disk parameter block (BDOS
 * function 31). CP/M-86 Plus and later give the free space with BDOS
 * function 46. CP/M-86 1.1 does not: there the free blocks are the zero
 * bits of the allocation vector (BDOS function 27). drive is 1 to 16, or 0
 * for the current drive. */
static int
drive_info(int drive, struct statvfs *st)
{
    int cur = __cpm_current_drive();
    int d = drive ? drive : cur;
    if (d != cur)
        __cpm_bdos(BDOS_SELECT_DISK, (uint16_t)(d - 1));
    /* SPT, BSH, BLM, EXM, DSM, DRM: the same in all versions. */
    uint8_t  dpb[9];
    uint32_t a = __cpm_bdos_es(BDOS_DPB_ADDR, 0);
    __cpm_farcopy(dpb, CPM_OFF(a), CPM_SEG(a), sizeof(dpb));
    unsigned bsh = dpb[2];
    uint16_t dsm = (uint16_t)(dpb[5] | (dpb[6] << 8));
    uint16_t drm = (uint16_t)(dpb[7] | (dpb[8] << 8));
    uint32_t free = 0;
    if ((__cpm_version & 0xff) >= 0x30) {
        uint8_t dma[__CPM_RECORD];
        __cpm_bdos(BDOS_SET_DMA, __CPM_PTR(dma));
        __cpm_bdos(BDOS_FREE_SPACE, (uint16_t)(d - 1));
        free = (dma[0] | ((uint32_t)dma[1] << 8) | ((uint32_t)dma[2] << 16)) >> bsh;
    } else {
        /* One bit for each block, the high bit first. */
        uint8_t  bits[32];
        uint32_t alloc = __cpm_bdos_es(BDOS_ALLOC_ADDR, 0);
        for (uint32_t b = 0; b <= dsm; b++) {
            if (b % (8 * sizeof(bits)) == 0) {
                uint16_t n = (uint16_t)((dsm - b) / 8 + 1);
                __cpm_farcopy(bits, (uint16_t)(CPM_OFF(alloc) + b / 8), CPM_SEG(alloc),
                              n < sizeof(bits) ? n : sizeof(bits));
            }
            if (!(bits[(b / 8) % sizeof(bits)] & (0x80 >> (b % 8))))
                free++;
        }
    }
    if (d != cur)
        __cpm_bdos(BDOS_SELECT_DISK, (uint16_t)(cur - 1));
    memset(st, 0, sizeof(*st));
    st->f_bsize = st->f_frsize = (unsigned long)__CPM_RECORD << bsh;
    st->f_blocks = (fsblkcnt_t)dsm + 1;
    st->f_bfree = st->f_bavail = free;
    st->f_files = (fsfilcnt_t)drm + 1;
    st->f_fsid = (unsigned long)d;
    st->f_namemax = 12;
    return 0;
}

/* statvfs() for the drive of a path. */
int
statvfs(const char * restrict path, struct statvfs * restrict st)
{
    int drive = __cpm_drive_path(path);
    if (drive < 0) {
        struct __cpm_fcb fcb;
        struct stat      s;
        if (__cpm_parse_name(&fcb, path, 0) < 0 || stat(path, &s) < 0)
            return -1;
        drive = fcb.dr;
    }
    return drive_info(drive, st);
}

/* statvfs() for the drive of an open file. */
int
fstatvfs(int fd, struct statvfs *st)
{
    struct __cpm_file *f = __cpm_fd(fd);
    if (f == NULL)
        return -1;
    return drive_info(f->device == __CPM_DEV_NONE ? f->fcb.dr : 0, st);
}
