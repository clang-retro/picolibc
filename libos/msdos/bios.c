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

/* The BIOS services of <bios.h>, with int86. */

#include "local-msdos.h"
#include <bios.h>
#include <i86.h>

/* Do disk service SERVICE (INT 13h) on *INFO. Return AX. */
unsigned
_bios_disk(unsigned service, struct diskinfo_t *info)
{
    union REGS    r;
    struct SREGS  s;
    unsigned long buf = (unsigned long)info->buffer;
    segread(&s);
    r.h.ah = (unsigned char)service;
    r.h.al = (unsigned char)info->nsectors;
    r.h.ch = (unsigned char)info->track;
    r.h.cl = (unsigned char)((info->sector & 0x3f) | ((info->track >> 2) & 0xc0));
    r.h.dh = (unsigned char)info->head;
    r.h.dl = (unsigned char)info->drive;
    r.x.bx = (unsigned short)buf;
    s.es = (unsigned short)(buf >> 16);
    int86x(0x13, &r, &r, &s);
    /* Reset and status give only AH. */
    return service <= _DISK_STATUS ? r.x.ax & 0xff00 : r.x.ax;
}

/* Return the equipment word (INT 11h). */
unsigned
_bios_equiplist(void)
{
    union REGS r;
    r.x.ax = 0;
    return (unsigned)int86(0x11, &r, &r);
}

/* Do keyboard service SERVICE (INT 16h). The ready services return 0
 * when the BIOS sets ZF (no key waits), and the shift services return
 * the shift state in AL (or AX for the enhanced keyboard). */
unsigned
_bios_keybrd(unsigned service)
{
    union REGS r;
    r.x.ax = (unsigned short)(service << 8);
    int86(0x16, &r, &r);
    switch (service) {
    case _KEYBRD_READY:
    case _NKEYBRD_READY:
        return (r.x.flags & INTR_ZF) ? 0 : r.x.ax;
    case _KEYBRD_SHIFTSTATUS:
        return r.h.al;
    default:
        return r.x.ax;
    }
}

/* Return the conventional memory in KiB (INT 12h). */
unsigned
_bios_memsize(void)
{
    union REGS r;
    r.x.ax = 0;
    return (unsigned)int86(0x12, &r, &r);
}

/* Do printer service SERVICE (INT 17h) on printer PRINTER. Return AX. */
unsigned
_bios_printer(unsigned service, unsigned printer, unsigned data)
{
    union REGS r;
    r.h.ah = (unsigned char)service;
    r.h.al = (unsigned char)data;
    r.x.dx = (unsigned short)printer;
    return (unsigned)int86(0x17, &r, &r);
}

/* Do serial service SERVICE (INT 14h) on port PORT. Return AX. */
unsigned
_bios_serialcom(unsigned service, unsigned port, unsigned data)
{
    union REGS r;
    r.h.ah = (unsigned char)service;
    r.h.al = (unsigned char)data;
    r.x.dx = (unsigned short)port;
    return (unsigned)int86(0x14, &r, &r);
}

/* Get or set the clock ticks since midnight (INT 1Ah) in *TICKS.
 * Return the midnight flag of the get service, else 0. */
unsigned
_bios_timeofday(unsigned service, long *ticks)
{
    union REGS r;
    r.h.ah = (unsigned char)service;
    if (service == _TIME_SETCLOCK) {
        r.x.cx = (unsigned short)((unsigned long)*ticks >> 16);
        r.x.dx = (unsigned short)*ticks;
        int86(0x1a, &r, &r);
        return 0;
    }
    int86(0x1a, &r, &r);
    *ticks = (long)(((unsigned long)r.x.cx << 16) | r.x.dx);
    return r.h.al;
}
