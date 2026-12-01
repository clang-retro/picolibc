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

/* <bios.h> of the DOS compilers: the PC BIOS services, with the names of
 * Microsoft C (_bios_disk and the others) and of Turbo C and Borland C++
 * (biosdisk and the others). */

#ifndef _BIOS_H_
#define _BIOS_H_

#include <sys/cdefs.h>

_BEGIN_STD_C

/* _bios_disk: the services (INT 13h) and the request. */
#define _DISK_RESET  0
#define _DISK_STATUS 1
#define _DISK_READ   2
#define _DISK_WRITE  3
#define _DISK_VERIFY 4
#define _DISK_FORMAT 5

struct diskinfo_t {
    unsigned    drive; /* 0 is A:, 0x80 the first hard disk */
    unsigned    head;
    unsigned    track;  /* the cylinder, 0 to 1023 */
    unsigned    sector; /* from 1 */
    unsigned    nsectors;
    void __far *buffer;
};
#define _diskinfo_t diskinfo_t

/* _bios_keybrd: the services (INT 16h). The _N forms are those of the
 * enhanced (101-key) keyboard. */
#define _KEYBRD_READ         0x00
#define _KEYBRD_READY        0x01
#define _KEYBRD_SHIFTSTATUS  0x02
#define _NKEYBRD_READ        0x10
#define _NKEYBRD_READY       0x11
#define _NKEYBRD_SHIFTSTATUS 0x12

/* _bios_printer: the services (INT 17h). */
#define _PRINTER_WRITE  0
#define _PRINTER_INIT   1
#define _PRINTER_STATUS 2

/* _bios_serialcom: the services (INT 14h), and the bits of the data byte
 * of _COM_INIT. */
#define _COM_INIT       0
#define _COM_SEND       1
#define _COM_RECEIVE    2
#define _COM_STATUS     3
#define _COM_CHR7       0x02
#define _COM_CHR8       0x03
#define _COM_STOP1      0x00
#define _COM_STOP2      0x04
#define _COM_NOPARITY   0x00
#define _COM_ODDPARITY  0x08
#define _COM_EVENPARITY 0x18
#define _COM_110        0x00
#define _COM_150        0x20
#define _COM_300        0x40
#define _COM_600        0x60
#define _COM_1200       0x80
#define _COM_2400       0xa0
#define _COM_4800       0xc0
#define _COM_9600       0xe0

/* _bios_timeofday: the services (INT 1Ah). */
#define _TIME_GETCLOCK 0
#define _TIME_SETCLOCK 1

/* Do a disk service on *__info. Return AX: the status in AH (0 is no
 * error) and, for read, write and verify, the sectors done in AL. */
unsigned _bios_disk(unsigned __service, struct diskinfo_t *__info);
/* Return the equipment word (INT 11h). */
unsigned _bios_equiplist(void);
/* Do a keyboard service. _KEYBRD_READY returns 0 when no key waits. A
 * key is the scan code in the high byte and the character in the low
 * byte. */
unsigned _bios_keybrd(unsigned __service);
/* Return the conventional memory in KiB (INT 12h). */
unsigned _bios_memsize(void);
/* Do a printer service on printer __printer (0 is LPT1). Return AX,
 * with the printer status in AH. */
unsigned _bios_printer(unsigned __service, unsigned __printer, unsigned __data);
/* Do a serial port service on port __port (0 is COM1). Return AX. */
unsigned _bios_serialcom(unsigned __service, unsigned __port, unsigned __data);
/* Get or set the clock ticks since midnight in *__ticks (18.2 for each
 * second). _TIME_GETCLOCK returns 1 when midnight passed since the last
 * read, else 0. */
unsigned _bios_timeofday(unsigned __service, long *__ticks);

/* The Turbo C names. They call the functions above. */

/* Do disk service __cmd. Return the status byte (0 is no error). */
static __inline__ int
biosdisk(int __cmd, int __drive, int __head, int __track, int __sector, int __nsects,
         void *__buffer)
{
    struct diskinfo_t __d;
    __d.drive = (unsigned)__drive;
    __d.head = (unsigned)__head;
    __d.track = (unsigned)__track;
    __d.sector = (unsigned)__sector;
    __d.nsectors = (unsigned)__nsects;
    __d.buffer = __buffer;
    return (int)(_bios_disk((unsigned)__cmd, &__d) >> 8);
}

/* Do serial service __cmd with byte __abyte on port __port. */
static __inline__ int
bioscom(int __cmd, char __abyte, int __port)
{
    return (int)_bios_serialcom((unsigned)__cmd, (unsigned)__port, (unsigned char)__abyte);
}

/* Return the equipment word. */
static __inline__ int
biosequip(void)
{
    return (int)_bios_equiplist();
}

/* Do keyboard service __cmd: 0 reads a key, 1 returns the waiting key
 * or 0, 2 returns the shift state. */
static __inline__ int
bioskey(int __cmd)
{
    return (int)_bios_keybrd((unsigned)__cmd);
}

/* Return the conventional memory in KiB. */
static __inline__ int
biosmemory(void)
{
    return (int)_bios_memsize();
}

/* Do printer service __cmd with byte __abyte on printer __port. Return
 * the status byte. */
static __inline__ int
biosprint(int __cmd, int __abyte, int __port)
{
    return (int)(_bios_printer((unsigned)__cmd, (unsigned)__port, (unsigned char)__abyte) >> 8);
}

/* With __cmd 0, return the clock ticks since midnight. With __cmd 1, set
 * them to __newtime. */
static __inline__ long
biostime(int __cmd, long __newtime)
{
    _bios_timeofday((unsigned)__cmd, &__newtime);
    return __newtime;
}

_END_STD_C

#endif /* _BIOS_H_ */
