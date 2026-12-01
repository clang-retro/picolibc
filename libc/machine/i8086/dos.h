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

/* <dos.h> of the DOS compilers: interrupt vectors and resident programs
 * (TSRs), as in Open Watcom and Microsoft C, the DOS calls of Microsoft C
 * (_dos_*) and of Borland C, and the timing, sound, port and memory
 * functions of Turbo C. int86 and the registers are in
 * <i86.h>, which this includes. */

#ifndef _DOS_H_
#define _DOS_H_

#include <sys/cdefs.h>
#include <i86.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The segment of the program segment prefix. */
extern unsigned short __msdos_psp;
#define _psp __msdos_psp

/* The handler of interrupt __intno (INT 21h function 35h). */
void(__interrupt __far *_dos_getvect(unsigned __intno))();

/* Point interrupt __intno at __handler (INT 21h function 25h). */
void _dos_setvect(unsigned __intno, void(__interrupt __far *__handler)());

/* End the program and stay resident (INT 21h function 31h), keeping
 * __memsize paragraphs of 16 bytes from the PSP, or, with 0, the program
 * up to the end of its heap. __retcode is the exit status. atexit
 * functions and destructors do not run, and open files stay open. */
__attribute__((__noreturn__)) void _dos_keep(unsigned __retcode, unsigned __memsize);

/* Called from an interrupt function: restore the registers it saved (with
 * any changes made to them) and jump to __handler, as if the interrupt
 * had gone to __handler, which returns to the interrupted program. */
__attribute__((__noreturn__)) void _chain_intr(void(__interrupt __far *__handler)());

/* Turbo C's names for the vector functions. They are functions, not
 * macros, so that the names stay free for members and parameters (such as
 * a "bool enable" parameter in C++ code that includes this header). */
static __inline__ void(__interrupt __far *getvect(unsigned __intno))()
{
    return _dos_getvect(__intno);
}

static __inline__ void
setvect(unsigned __intno, void(__interrupt __far *__handler)())
{
    _dos_setvect(__intno, __handler);
}

static __inline__ void
disable(void)
{
    _disable();
}

static __inline__ void
enable(void)
{
    _enable();
}

/* Wait __ms milliseconds, timed by the 8253 timer. */
void delay(unsigned __ms);
/* Sound the PC speaker at __hz hertz, until nosound(). */
void sound(unsigned __hz);
void nosound(void);

/* I/O ports, as in Turbo C. */
static __inline__ unsigned char
inportb(unsigned __port)
{
    unsigned char __v;
    __asm__ __volatile__("inb %w1, %b0" : "=a"(__v) : "Nd"((unsigned short)__port));
    return __v;
}

static __inline__ unsigned
inport(unsigned __port)
{
    unsigned short __v;
    __asm__ __volatile__("inw %w1, %w0" : "=a"(__v) : "Nd"((unsigned short)__port));
    return __v;
}

static __inline__ void
outportb(unsigned __port, unsigned char __value)
{
    __asm__ __volatile__("outb %b0, %w1" : : "a"(__value), "Nd"((unsigned short)__port));
}

static __inline__ void
outport(unsigned __port, unsigned __value)
{
    __asm__ __volatile__("outw %w0, %w1"
                         :
                         : "a"((unsigned short)__value), "Nd"((unsigned short)__port));
}

/* Read and write memory at segment:offset, as in Turbo C. These are
 * functions too, since a peek() macro would break C++'s istream::peek(). */
static __inline__ int
peek(unsigned __s, unsigned __o)
{
    return *(int __far *)MK_FP(__s, __o);
}

static __inline__ char
peekb(unsigned __s, unsigned __o)
{
    return *(char __far *)MK_FP(__s, __o);
}

static __inline__ void
poke(unsigned __s, unsigned __o, int __v)
{
    *(int __far *)MK_FP(__s, __o) = __v;
}

static __inline__ void
pokeb(unsigned __s, unsigned __o, char __v)
{
    *(char __far *)MK_FP(__s, __o) = __v;
}

/* The file attributes of the DOS calls. */
#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_VOLID  0x08
#define _A_SUBDIR 0x10
#define _A_ARCH   0x20

/* A file that _dos_findfirst finds: the DOS disk transfer area. */
struct find_t {
    char     reserved[21];
    char     attrib;
    unsigned wr_time;
    unsigned wr_date;
    long     size;
    char     name[13];
};

/* The date and the time of the DOS clock, for Microsoft C. */
struct dosdate_t {
    unsigned char day;
    unsigned char month;
    unsigned int  year;
    unsigned char dayofweek;
};
struct dostime_t {
    unsigned char hour;
    unsigned char minute;
    unsigned char second;
    unsigned char hsecond;
};

/* The free space of a disk, for _dos_getdiskfree. */
struct diskfree_t {
    unsigned total_clusters;
    unsigned avail_clusters;
    unsigned sectors_per_cluster;
    unsigned bytes_per_sector;
};

/* The extended error of the last DOS call (INT 21h function 59h). The
 * members have the names of Microsoft C and of Borland C (de_ prefix);
 * in C++ the class is errclass. */
struct DOSERROR {
    union {
        int exterror;
        int de_exterror;
    };
    union {
#ifndef __cplusplus
        char class;
#endif
        char errclass;
        char de_class;
    };
    union {
        char action;
        char de_action;
    };
    union {
        char locus;
        char de_locus;
    };
};

/* Microsoft C: the DOS calls. Each one returns 0, or the DOS error code
 * and sets errno. */
unsigned _dos_allocmem(unsigned __paras, unsigned *__seg);
unsigned _dos_freemem(unsigned __seg);
unsigned _dos_setblock(unsigned __paras, unsigned __seg, unsigned *__max);
unsigned _dos_open(const char *__path, unsigned __mode, int *__handle);
unsigned _dos_creat(const char *__path, unsigned __attrib, int *__handle);
unsigned _dos_creatnew(const char *__path, unsigned __attrib, int *__handle);
unsigned _dos_close(int __handle);
unsigned _dos_read(int __handle, void __far *__buf, unsigned __count, unsigned *__done);
unsigned _dos_write(int __handle, const void __far *__buf, unsigned __count, unsigned *__done);
unsigned _dos_findfirst(const char *__path, unsigned __attrib, struct find_t *__file);
unsigned _dos_findnext(struct find_t *__file);
unsigned _dos_getfileattr(const char *__path, unsigned *__attrib);
unsigned _dos_setfileattr(const char *__path, unsigned __attrib);
unsigned _dos_getftime(int __handle, unsigned *__date, unsigned *__time);
unsigned _dos_setftime(int __handle, unsigned __date, unsigned __time);
unsigned _dos_getdiskfree(unsigned __drive, struct diskfree_t *__free);
void     _dos_getdrive(unsigned *__drive);
void     _dos_setdrive(unsigned __drive, unsigned *__drives);
void     _dos_getdate(struct dosdate_t *__date);
unsigned _dos_setdate(struct dosdate_t *__date);
void     _dos_gettime(struct dostime_t *__time);
unsigned _dos_settime(struct dostime_t *__time);
int      _dosexterr(struct DOSERROR *__err);
/* Call DOS function __fn with DX = __dx and AL = __al. Return AX. */
int      bdos(int __fn, unsigned __dx, unsigned __al);

/* The critical error handler (INT 24h). DOS calls the handler when a disk
 * or a device does not respond. The handler must end with _hardresume or
 * _hardretn, or return, which aborts the program. */
#define _HARDERR_IGNORE 0
#define _HARDERR_RETRY  1
#define _HARDERR_ABORT  2
#define _HARDERR_FAIL   3
void _harderr(void(__far *__handler)(unsigned __deverror, unsigned __errcode,
                                     unsigned __far *__devhdr));
__attribute__((__noreturn__)) void _hardresume(int __result);
__attribute__((__noreturn__)) void _hardretn(int __error);

/* Borland C: the same calls with other names and structures. */
struct date {
    int  da_year;
    char da_day;
    char da_mon;
};
struct time {
    unsigned char ti_min;
    unsigned char ti_hour;
    unsigned char ti_hund;
    unsigned char ti_sec;
};
struct dfree {
    unsigned df_avail;
    unsigned df_total;
    unsigned df_bsec;
    unsigned df_sclus;
};
struct fatinfo {
    char     fi_sclus;
    char     fi_fatid;
    unsigned fi_nclus;
    int      fi_bysec;
};
/* The country data of INT 21h function 38h. */
struct COUNTRY {
    int  co_date;
    char co_curr[5];
    char co_thsep[2];
    char co_desep[2];
    char co_dtsep[2];
    char co_tmsep[2];
    char co_currstyle;
    char co_digits;
    char co_time;
    void(__far *co_case)(void);
    char co_dasep[2];
    char co_fill[10];
};
/* A file control block, and an extended one. */
struct fcb {
    char  fcb_drive;
    char  fcb_name[8], fcb_ext[3];
    short fcb_curblk, fcb_recsize;
    long  fcb_filsize;
    short fcb_date;
    char  fcb_resv[10], fcb_currec;
    long  fcb_random;
};
struct xfcb {
    char       xfcb_flag;
    char       xfcb_resv[5];
    char       xfcb_attr;
    struct fcb xfcb_fcb;
};
/* The registers of intr. */
struct REGPACK {
    unsigned r_ax, r_bx, r_cx, r_dx;
    unsigned r_bp, r_si, r_di, r_ds, r_es, r_flags;
};

/* The options of parsfnm (INT 21h function 29h). */
#define WILDCARDS 0x01
#define EXTENSION 0x02
#define FILENAME  0x04
#define DIRECTORY 0x08
#define DRIVE     0x10

int             absread(int __drive, int __nsects, long __lsect, void *__buf);
int             abswrite(int __drive, int __nsects, long __lsect, void *__buf);
int             allocmem(unsigned __paras, unsigned *__seg);
int             freemem(unsigned __seg);
int             setblock(unsigned __seg, unsigned __paras);
int             bdosptr(int __fn, void *__arg, unsigned __al);
struct COUNTRY *country(int __code, struct COUNTRY *__cp);
void            ctrlbrk(int (*__handler)(void));
int             dosexterr(struct DOSERROR *__err);
long            dostounix(struct date *__d, struct time *__t);
void            unixtodos(long __time, struct date *__d, struct time *__t);
/* getdate of POSIX (XSI) has the same name: with _XOPEN_SOURCE or
 * _GNU_SOURCE, call __dos_getdate. */
void            __dos_getdate(struct date *__d);
#if !(__XSI_VISIBLE >= 4)
void getdate(struct date *__d) __asm__("___dos_getdate");
#endif
void        setdate(struct date *__d);
void        gettime(struct time *__t);
void        settime(struct time *__t);
void        getdfree(unsigned char __drive, struct dfree *__df);
char __far *getdta(void);
void        setdta(char __far *__dta);
void        getfat(unsigned char __drive, struct fatinfo *__fi);
void        getfatd(struct fatinfo *__fi);
unsigned    getpsp(void);
int         getcbrk(void);
int         setcbrk(int __value);
int         getverify(void);
void        setverify(int __value);
void        harderr(int (*__handler)(int __errval, int __ax, int __bp, int __si));
__attribute__((__noreturn__)) void hardresume(int __axret);
__attribute__((__noreturn__)) void hardretn(int __retn);
void                               intr(int __intno, struct REGPACK *__r);
__attribute__((__noreturn__)) void keep(unsigned char __status, unsigned __paras);
char                              *parsfnm(const char *__cmdline, struct fcb *__fcb, int __opt);
int                                randbrd(struct fcb *__fcb, int __rcnt);
int                                randbwr(struct fcb *__fcb, int __rcnt);
unsigned                           sleep(unsigned __seconds);

/* Do software interrupt __intno, which must be a constant. */
#define geninterrupt(__intno) __asm__ __volatile__("int %0" : : "i"(__intno) : "memory")

#ifdef __cplusplus
}
#endif

#endif /* _DOS_H_ */
