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

/* The DOS calls of Borland C in <dos.h>: memory, dates and times, disks,
 * the disk transfer area, the country data, file control blocks and the
 * DOS flags. */

#include "local-msdos.h"
#include <dos.h>
#include <i86.h>
#include <time.h>

/* Do the DOS call in *R. Return 0, or -1 and set errno. */
static int
call(struct __msdos_regs *r)
{
    if (__msdos_int21(r))
        return __msdos_error(r->ax);
    return 0;
}

/* The segment and the offset of a far pointer, for DS:DX. */
#define FSEG(p) ((uint16_t)((uint32_t)(const void __far *)(p) >> 16))
#define FOFF(p) ((uint16_t)(uint32_t)(const void __far *)(p))

/* Read or write (WRITE nonzero) NSECTS sectors from LSECT of DRIVE (0 is
 * A) with INT 25h or 26h. The registers are AL = drive, CX = count, DX =
 * sector, DS:BX = buffer. Return 0, or 0x10000 plus the error in AX. */
uint32_t __msdos_absio(unsigned write, unsigned drive, unsigned count, unsigned sector,
                       void __far *buf);

/* The packet of INT 25h and 26h for a sector number above 65535. */
struct absio_packet {
    uint32_t    sector;
    uint16_t    count;
    void __far *buf;
};

/* Read or write sectors with the old call, or with a packet when the
 * sector number is too large or the partition is larger than 32 MiB. */
static int
absio(unsigned write, int drive, int nsects, long lsect, void *buf)
{
    uint32_t r = 0x10207;
    if ((unsigned long)lsect <= 0xffffUL)
        r = __msdos_absio(write, (unsigned)drive, (unsigned)nsects, (unsigned)lsect,
                          (void __far *)buf);
    if ((r & 0xffff) == 0x0207 && (r >> 16)) {
        /* DOS 4 and later: CX = FFFFh, DS:BX = the packet. */
        struct absio_packet p = { (uint32_t)lsect, (uint16_t)nsects, (void __far *)buf };
        r = __msdos_absio(write, (unsigned)drive, 0xffff, 0, (void __far *)&p);
    }
    if (r >> 16) {
        errno = EIO;
        return -1;
    }
    return 0;
}

/* Read NSECTS sectors from sector LSECT of DRIVE (0 is A) to BUF. */
int
absread(int drive, int nsects, long lsect, void *buf)
{
    return absio(0, drive, nsects, lsect, buf);
}

/* Write NSECTS sectors from BUF to sector LSECT of DRIVE (0 is A). */
int
abswrite(int drive, int nsects, long lsect, void *buf)
{
    return absio(1, drive, nsects, lsect, buf);
}

/* Allocate PARAS paragraphs of DOS memory and put the segment in *SEG.
 * Return -1, or on failure the size of the largest free block. */
int
allocmem(unsigned paras, unsigned *seg)
{
    uint16_t s;
    if (__msdos_allocmem((uint16_t)paras, &s))
        return s;
    *seg = s;
    return -1;
}

/* Free the DOS memory block at SEG. Return 0, or -1 and set errno. */
int
freemem(unsigned seg)
{
    struct __msdos_regs r = { .ax = 0x4900, .es = (uint16_t)seg };
    return call(&r);
}

/* Change the size of the DOS memory block at SEG to PARAS paragraphs.
 * Return -1, or on failure the largest possible size. */
int
setblock(unsigned seg, unsigned paras)
{
    struct __msdos_regs r = { .ax = 0x4a00, .bx = (uint16_t)paras, .es = (uint16_t)seg };
    if (call(&r))
        return r.bx;
    return -1;
}

/* Call DOS function FN with DS:DX = ARG and AL. Return AX, or -1 and set
 * errno. */
int
bdosptr(int fn, void *arg, unsigned al)
{
    struct __msdos_regs r = { .ax = (uint16_t)((fn & 0xff) << 8 | (al & 0xff)),
                              .dx = __MSDOS_OFF(arg),
                              .ds = __MSDOS_SEG(arg) };
    if (call(&r))
        return -1;
    return r.ax;
}

/* Get the country data of country CODE (0 is the current country) into
 * *CP, or with CP equal to (struct COUNTRY *)-1 make CODE the current
 * country (function 38h). Return CP, or NULL and set errno. */
struct COUNTRY *
country(int code, struct COUNTRY *cp)
{
    struct __msdos_regs r = { .ax = 0x3800 };
    if (code < 0xff)
        r.ax |= (uint16_t)code;
    else {
        r.ax |= 0xff;
        r.bx = (uint16_t)code;
    }
    if (cp == (struct COUNTRY *)-1)
        r.dx = 0xffff;
    else {
        r.dx = __MSDOS_OFF(cp);
        r.ds = __MSDOS_SEG(cp);
    }
    if (call(&r))
        return 0;
    return cp;
}

/* Return the seconds since 1970 of the DOS date *D and time *T, as time()
 * gives them for the DOS clock. */
long
dostounix(struct date *d, struct time *t)
{
    struct tm tm = { .tm_year = d->da_year - 1900,
                     .tm_mon = d->da_mon - 1,
                     .tm_mday = d->da_day,
                     .tm_hour = t->ti_hour,
                     .tm_min = t->ti_min,
                     .tm_sec = t->ti_sec };
    return (long)__msdos_mktime(&tm);
}

/* Put the DOS date and time of TIME (seconds since 1970) in *D and *T:
 * the opposite of dostounix. */
void
unixtodos(long time, struct date *d, struct time *t)
{
    time_t    tt = (time_t)time;
    struct tm tm;
    gmtime_r(&tt, &tm);
    d->da_year = tm.tm_year + 1900;
    d->da_mon = (char)(tm.tm_mon + 1);
    d->da_day = (char)tm.tm_mday;
    t->ti_hour = (unsigned char)tm.tm_hour;
    t->ti_min = (unsigned char)tm.tm_min;
    t->ti_sec = (unsigned char)tm.tm_sec;
    t->ti_hund = 0;
}

/* Put the date of the DOS clock in *D: getdate of <dos.h>. */
void
__dos_getdate(struct date *d)
{
    struct __msdos_regs r = { .ax = 0x2a00 };
    __msdos_int21(&r);
    d->da_year = r.cx;
    d->da_mon = (char)(r.dx >> 8);
    d->da_day = (char)r.dx;
}

/* Set the date of the DOS clock. */
void
setdate(struct date *d)
{
    struct __msdos_regs r = { .ax = 0x2b00,
                              .cx = (uint16_t)d->da_year,
                              .dx = (uint16_t)((uint8_t)d->da_mon << 8 | (uint8_t)d->da_day) };
    __msdos_int21(&r);
}

/* Put the time of the DOS clock in *T. */
void
gettime(struct time *t)
{
    struct __msdos_regs r = { .ax = 0x2c00 };
    __msdos_int21(&r);
    t->ti_hour = r.cx >> 8;
    t->ti_min = (unsigned char)r.cx;
    t->ti_sec = r.dx >> 8;
    t->ti_hund = (unsigned char)r.dx;
}

/* Set the time of the DOS clock. */
void
settime(struct time *t)
{
    struct __msdos_regs r = { .ax = 0x2d00,
                              .cx = (uint16_t)(t->ti_hour << 8 | t->ti_min),
                              .dx = (uint16_t)(t->ti_sec << 8 | t->ti_hund) };
    __msdos_int21(&r);
}

/* Put the free space of DRIVE (0 is the current drive, 1 is A) in *DF.
 * On failure df_sclus is 0xFFFF. */
void
getdfree(unsigned char drive, struct dfree *df)
{
    struct __msdos_regs r = { .ax = 0x3600, .dx = drive };
    __msdos_int21(&r);
    df->df_sclus = r.ax;
    df->df_avail = r.bx;
    df->df_bsec = r.cx;
    df->df_total = r.dx;
}

/* Return the disk transfer area (function 2Fh). */
char __far *
getdta(void)
{
    struct __msdos_regs r = { .ax = 0x2f00 };
    __msdos_int21(&r);
    return (char __far *)(((uint32_t)r.es << 16) | r.bx);
}

/* Set the disk transfer area to DTA (function 1Ah). */
void
setdta(char __far *dta)
{
    struct __msdos_regs r = { .ax = 0x1a00, .dx = FOFF(dta), .ds = FSEG(dta) };
    __msdos_int21(&r);
}

/* Do FAT function FN (1Bh or 1Ch) for DL = DRIVE and fill in *FI. DOS
 * returns the media byte at DS:BX, thus this uses intdosx. */
static void
fat(unsigned fn, unsigned drive, struct fatinfo *fi)
{
    union REGS   r;
    struct SREGS s;
    segread(&s);
    r.x.ax = (unsigned short)(fn << 8);
    r.x.dx = (unsigned short)drive;
    intdosx(&r, &r, &s);
    fi->fi_sclus = (char)r.h.al;
    fi->fi_bysec = r.x.cx;
    fi->fi_nclus = r.x.dx;
    fi->fi_fatid = r.h.al == 0xff ? 0 : *(char __far *)MK_FP(s.ds, r.x.bx);
}

/* Put the FAT data of DRIVE (0 is the current drive, 1 is A) in *FI. */
void
getfat(unsigned char drive, struct fatinfo *fi)
{
    fat(0x1c, drive, fi);
}

/* Put the FAT data of the current drive in *FI. */
void
getfatd(struct fatinfo *fi)
{
    fat(0x1b, 0, fi);
}

/* Return the segment of the program segment prefix. */
unsigned
getpsp(void)
{
    return __msdos_psp;
}

/* Return the Ctrl-Break check flag: 1 when DOS checks for Ctrl-Break in
 * all calls, 0 when only in the character calls. */
int
getcbrk(void)
{
    struct __msdos_regs r = { .ax = 0x3300 };
    __msdos_int21(&r);
    return r.dx & 0xff;
}

/* Set the Ctrl-Break check flag to VALUE (0 or 1). Return VALUE. */
int
setcbrk(int value)
{
    struct __msdos_regs r = { .ax = 0x3301, .dx = (uint16_t)(value ? 1 : 0) };
    __msdos_int21(&r);
    return value;
}

/* Return the verify flag of disk writes (function 54h). */
int
getverify(void)
{
    struct __msdos_regs r = { .ax = 0x5400 };
    __msdos_int21(&r);
    return r.ax & 0xff;
}

/* Set the verify flag of disk writes to VALUE (0 or 1, function 2Eh). */
void
setverify(int value)
{
    struct __msdos_regs r = { .ax = (uint16_t)(0x2e00 | (value ? 1 : 0)) };
    __msdos_int21(&r);
}

#ifndef __WINDOWS__
/* Stay resident with PARAS paragraphs and exit status STATUS. */
void
keep(unsigned char status, unsigned paras)
{
    _dos_keep(status, paras);
}
#endif

/* Parse a file name at CMDLINE into *FCB with the options OPT (function
 * 29h). Return the character after the name, or NULL on error. */
char *
parsfnm(const char *cmdline, struct fcb *fcb, int opt)
{
    struct __msdos_regs r = { .ax = (uint16_t)(0x2900 | (opt & 0xff)),
                              .si = __MSDOS_OFF(cmdline),
                              .di = __MSDOS_OFF(fcb),
                              .ds = __MSDOS_SEG(cmdline),
                              .es = __MSDOS_SEG(fcb) };
    __msdos_int21(&r);
    if ((r.ax & 0xff) == 0xff)
        return 0;
    return (char *)cmdline + (uint16_t)(r.si - __MSDOS_OFF(cmdline));
}

/* Do random block function FN (27h or 28h) for RCNT records of *FCB. */
static int
randblock(unsigned fn, struct fcb *fcb, int rcnt)
{
    /* The FCB calls use the DTA as the buffer. */
    struct __msdos_regs r = { .ax = (uint16_t)(fn << 8),
                              .cx = (uint16_t)rcnt,
                              .dx = __MSDOS_OFF(fcb),
                              .ds = __MSDOS_SEG(fcb) };
    __msdos_int21(&r);
    return r.ax & 0xff;
}

/* Read RCNT records of the file of *FCB at its random record to the DTA.
 * Return the DOS code: 0, 1 at the end, 2 for a DTA too small, 3 for a
 * partial record at the end. */
int
randbrd(struct fcb *fcb, int rcnt)
{
    return randblock(0x27, fcb, rcnt);
}

/* Write RCNT records from the DTA to the file of *FCB at its random
 * record. Return 0, 1 for a full disk, or 2 for a DTA too small. */
int
randbwr(struct fcb *fcb, int rcnt)
{
    return randblock(0x28, fcb, rcnt);
}
