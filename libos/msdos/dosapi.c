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

/* The DOS calls of Microsoft C (_dos_* in <dos.h>). Each one is one INT
 * 21h call. The calls that can fail return 0, or the DOS error code and
 * set errno. */

#include "local-msdos.h"
#include <dos.h>

/* Do the DOS call in *R. Return 0, or the DOS error code with errno
 * set. */
static unsigned
call(struct __msdos_regs *r)
{
    if (__msdos_int21(r)) {
        __msdos_error(r->ax);
        return r->ax;
    }
    return 0;
}

/* The segment and the offset of a far pointer, for DS:DX. */
#define FSEG(p) ((uint16_t)((uint32_t)(const void __far *)(p) >> 16))
#define FOFF(p) ((uint16_t)(uint32_t)(const void __far *)(p))

#ifdef __WINDOWS__
/* DOS function 48h. Returns 0 and the segment in *SEG, or the DOS error
 * code and the largest free block in *SEG. */
unsigned
__msdos_allocmem(uint16_t paras, uint16_t *seg)
{
    struct __msdos_regs r = { .ax = 0x4800, .bx = paras };
    unsigned            err = call(&r);
    *seg = err ? r.bx : r.ax;
    return err;
}
#endif

/* Allocate PARAS paragraphs of DOS memory (function 48h). Put the segment
 * in *SEG, or on failure the size of the largest free block. The memory
 * after the heap goes back to DOS when DOS has no block that large. */
unsigned
_dos_allocmem(unsigned paras, unsigned *seg)
{
    uint16_t s;
    unsigned err = __msdos_allocmem((uint16_t)paras, &s);
    *seg = s;
    return err;
}

/* Free the DOS memory block at segment SEG (function 49h). */
unsigned
_dos_freemem(unsigned seg)
{
    struct __msdos_regs r = { .ax = 0x4900, .es = (uint16_t)seg };
    return call(&r);
}

/* Change the size of the DOS memory block at SEG to PARAS paragraphs
 * (function 4Ah). On failure put the largest possible size in *MAX. */
unsigned
_dos_setblock(unsigned paras, unsigned seg, unsigned *max)
{
    struct __msdos_regs r = { .ax = 0x4a00, .bx = (uint16_t)paras, .es = (uint16_t)seg };
    unsigned            err = call(&r);
    if (err && max)
        *max = r.bx;
    return err;
}

/* Open the file PATH with the access and sharing MODE (function 3Dh). */
unsigned
_dos_open(const char *path, unsigned mode, int *handle)
{
    struct __msdos_regs r
        = { .ax = 0x3d00 | (mode & 0xff), .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path) };
    unsigned err = call(&r);
    if (!err)
        *handle = r.ax;
    return err;
}

/* Create the file PATH with the attributes ATTRIB by DOS function FN. */
static unsigned
create(uint16_t fn, const char *path, unsigned attrib, int *handle)
{
    struct __msdos_regs r
        = { .ax = fn, .cx = (uint16_t)attrib, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path) };
    unsigned err = call(&r);
    if (!err)
        *handle = r.ax;
    return err;
}

/* Create or empty the file PATH (function 3Ch). */
unsigned
_dos_creat(const char *path, unsigned attrib, int *handle)
{
    unsigned err = create(0x3c00, path, attrib, handle);
    if (!err) {
        /* DOS empties an existing file, but some emulators (emu2) do not;
         * writing 0 bytes at the start empties it anyway (as open.c). */
        struct __msdos_regs w = { .ax = 0x4000, .bx = (uint16_t)*handle };
        __msdos_int21(&w);
    }
    return err;
}

/* Create the file PATH, which must not exist (function 5Bh). */
unsigned
_dos_creatnew(const char *path, unsigned attrib, int *handle)
{
    return create(0x5b00, path, attrib, handle);
}

/* Close the file HANDLE (function 3Eh). */
unsigned
_dos_close(int handle)
{
    struct __msdos_regs r = { .ax = 0x3e00, .bx = (uint16_t)handle };
    return call(&r);
}

/* Read COUNT bytes from HANDLE to BUF (function 3Fh). Put the number of
 * bytes read in *DONE. */
unsigned
_dos_read(int handle, void __far *buf, unsigned count, unsigned *done)
{
    struct __msdos_regs r
        = { .ax = 0x3f00, .bx = (uint16_t)handle, .cx = count, .dx = FOFF(buf), .ds = FSEG(buf) };
    unsigned err = call(&r);
    *done = err ? 0 : r.ax;
    return err;
}

/* Write COUNT bytes from BUF to HANDLE (function 40h). Put the number of
 * bytes written in *DONE. */
unsigned
_dos_write(int handle, const void __far *buf, unsigned count, unsigned *done)
{
    struct __msdos_regs r
        = { .ax = 0x4000, .bx = (uint16_t)handle, .cx = count, .dx = FOFF(buf), .ds = FSEG(buf) };
    unsigned err = call(&r);
    *done = err ? 0 : r.ax;
    return err;
}

/* Set the DTA to FILE, do the search call in *R, and set the DTA back. */
static unsigned
find(struct __msdos_regs *r, struct find_t *file)
{
    struct __msdos_regs d = { .ax = 0x2f00 };
    __msdos_int21(&d);
    uint16_t oldseg = d.es, oldoff = d.bx;
    d = (struct __msdos_regs) { .ax = 0x1a00, .dx = __MSDOS_OFF(file), .ds = __MSDOS_SEG(file) };
    __msdos_int21(&d);
    unsigned err = call(r);
    d = (struct __msdos_regs) { .ax = 0x1a00, .dx = oldoff, .ds = oldseg };
    __msdos_int21(&d);
    return err;
}

/* Find the first file that matches PATH and ATTRIB (function 4Eh). */
unsigned
_dos_findfirst(const char *path, unsigned attrib, struct find_t *file)
{
    struct __msdos_regs r = {
        .ax = 0x4e00, .cx = (uint16_t)attrib, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path)
    };
    return find(&r, file);
}

/* Find the next file of the search in *FILE (function 4Fh). */
unsigned
_dos_findnext(struct find_t *file)
{
    struct __msdos_regs r = { .ax = 0x4f00 };
    return find(&r, file);
}

/* Put the attributes of the file PATH in *ATTRIB (function 4300h). */
unsigned
_dos_getfileattr(const char *path, unsigned *attrib)
{
    struct __msdos_regs r = { .ax = 0x4300, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path) };
    unsigned            err = call(&r);
    if (!err)
        *attrib = r.cx;
    return err;
}

/* Set the attributes of the file PATH (function 4301h). */
unsigned
_dos_setfileattr(const char *path, unsigned attrib)
{
    struct __msdos_regs r = {
        .ax = 0x4301, .cx = (uint16_t)attrib, .dx = __MSDOS_OFF(path), .ds = __MSDOS_SEG(path)
    };
    return call(&r);
}

/* Put the date and the time of the file HANDLE in *DATE and *TIME
 * (function 5700h). */
unsigned
_dos_getftime(int handle, unsigned *date, unsigned *time)
{
    struct __msdos_regs r = { .ax = 0x5700, .bx = (uint16_t)handle };
    unsigned            err = call(&r);
    if (!err) {
        *date = r.dx;
        *time = r.cx;
    }
    return err;
}

/* Set the date and the time of the file HANDLE (function 5701h). */
unsigned
_dos_setftime(int handle, unsigned date, unsigned time)
{
    struct __msdos_regs r
        = { .ax = 0x5701, .bx = (uint16_t)handle, .cx = (uint16_t)time, .dx = (uint16_t)date };
    return call(&r);
}

/* Put the free space of DRIVE (0 is the current drive, 1 is A) in *DF
 * (function 36h). */
unsigned
_dos_getdiskfree(unsigned drive, struct diskfree_t *df)
{
    struct __msdos_regs r = { .ax = 0x3600, .dx = (uint16_t)drive };
    __msdos_int21(&r);
    if (r.ax == 0xffff) {
        errno = EINVAL;
        return 0x0f;
    }
    df->sectors_per_cluster = r.ax;
    df->avail_clusters = r.bx;
    df->bytes_per_sector = r.cx;
    df->total_clusters = r.dx;
    return 0;
}

/* Put the current drive (1 is A) in *DRIVE (function 19h). */
void
_dos_getdrive(unsigned *drive)
{
    struct __msdos_regs r = { .ax = 0x1900 };
    __msdos_int21(&r);
    *drive = (r.ax & 0xff) + 1;
}

/* Make DRIVE (1 is A) the current drive and put the number of drives in
 * *DRIVES (function 0Eh). */
void
_dos_setdrive(unsigned drive, unsigned *drives)
{
    struct __msdos_regs r = { .ax = 0x0e00, .dx = (uint16_t)(drive - 1) };
    __msdos_int21(&r);
    *drives = r.ax & 0xff;
}

/* Put the date of the DOS clock in *DATE (function 2Ah). */
void
_dos_getdate(struct dosdate_t *date)
{
    struct __msdos_regs r = { .ax = 0x2a00 };
    __msdos_int21(&r);
    date->year = r.cx;
    date->month = r.dx >> 8;
    date->day = r.dx & 0xff;
    date->dayofweek = r.ax & 0xff;
}

/* Set the date of the DOS clock (function 2Bh). */
unsigned
_dos_setdate(struct dosdate_t *date)
{
    struct __msdos_regs r
        = { .ax = 0x2b00, .cx = date->year, .dx = (uint16_t)(date->month << 8 | date->day) };
    __msdos_int21(&r);
    if ((r.ax & 0xff) != 0) {
        errno = EINVAL;
        return 1;
    }
    return 0;
}

/* Put the time of the DOS clock in *TIME (function 2Ch). */
void
_dos_gettime(struct dostime_t *time)
{
    struct __msdos_regs r = { .ax = 0x2c00 };
    __msdos_int21(&r);
    time->hour = r.cx >> 8;
    time->minute = r.cx & 0xff;
    time->second = r.dx >> 8;
    time->hsecond = r.dx & 0xff;
}

/* Set the time of the DOS clock (function 2Dh). */
unsigned
_dos_settime(struct dostime_t *time)
{
    struct __msdos_regs r = { .ax = 0x2d00,
                              .cx = (uint16_t)(time->hour << 8 | time->minute),
                              .dx = (uint16_t)(time->second << 8 | time->hsecond) };
    __msdos_int21(&r);
    if ((r.ax & 0xff) != 0) {
        errno = EINVAL;
        return 1;
    }
    return 0;
}

/* Put the extended error of the last DOS call in *ERR (function 59h).
 * Return the error code. */
int
_dosexterr(struct DOSERROR *err)
{
    /* Function 59h changes BP, SI, DI, DS and ES: keep them here. */
    uint16_t ax, bx, cx;
    __asm__ volatile("pushw %%bp\n\t"
                     "pushw %%si\n\t"
                     "pushw %%di\n\t"
                     "pushw %%ds\n\t"
                     "pushw %%es\n\t"
                     "int $0x21\n\t"
                     "popw %%es\n\t"
                     "popw %%ds\n\t"
                     "popw %%di\n\t"
                     "popw %%si\n\t"
                     "popw %%bp"
                     : "=a"(ax), "=b"(bx), "=c"(cx)
                     : "a"(0x5900), "b"(0)
                     : "dx", "memory");
    if (err) {
        err->exterror = ax;
        err->errclass = bx >> 8;
        err->action = bx & 0xff;
        err->locus = cx >> 8;
    }
    return ax;
}

/* Borland's name of _dosexterr. */
int
dosexterr(struct DOSERROR *err)
{
    return _dosexterr(err);
}

/* Call DOS function FN with DX and AL. Return AX. */
int
bdos(int fn, unsigned dx, unsigned al)
{
    struct __msdos_regs r = { .ax = (uint16_t)((fn & 0xff) << 8 | (al & 0xff)), .dx = dx };
    __msdos_int21(&r);
    return r.ax;
}
