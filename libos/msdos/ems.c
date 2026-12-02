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

/* The EMS client of <ems.h>, through INT 67h. A 32-bit program calls INT
 * 67h in real mode with DPMI function 0300h. */

#include "local-msdos.h"
#include <ems.h>
#include <string.h>
#ifdef __DPMI__
#include <dpmi.h>
#else
#include <dos.h>
#endif

#ifndef __DPMI__
struct __msdos_iregs {
    uint16_t ax, bx, cx, dx, si, di, ds, es, flags, bp;
};

void __msdos_intr(unsigned intno, struct __msdos_iregs *r);
#endif

/* The registers of an EMS call. */
struct eregs {
    uint16_t ax, bx, cx, dx;
};

/* The state of the manager: 0 not looked for, 1 found, -1 not found. */
static signed char state;
/* The EMS version and the segment of the page frame. */
static uint16_t    version, frame;

/* Calls INT 67h with the registers in *r and puts the result registers in
 * *r. Gives the error code in AH. */
static int
ecall(struct eregs *r)
{
#ifdef __DPMI__
    __dpmi_regs d;
    memset(&d, 0, sizeof d);
    d.x.ax = r->ax;
    d.x.bx = r->bx;
    d.x.cx = r->cx;
    d.x.dx = r->dx;
    if (__dpmi_int(0x67, &d) < 0)
        return EMS_E_SOFTWARE;
    r->ax = d.x.ax;
    r->bx = d.x.bx;
    r->cx = d.x.cx;
    r->dx = d.x.dx;
#else
    struct __msdos_iregs i;
    uint16_t             ds;
    __asm__("movw %%ds, %0" : "=r"(ds));
    memset(&i, 0, sizeof i);
    i.ax = r->ax;
    i.bx = r->bx;
    i.cx = r->cx;
    i.dx = r->dx;
    i.ds = i.es = ds;
    __msdos_intr(0x67, &i);
    r->ax = i.ax;
    r->bx = i.bx;
    r->cx = i.cx;
    r->dx = i.dx;
#endif
    return r->ax >> 8;
}

/* Copies n bytes at real-mode address seg:off to dst. */
static void
read_real(void *dst, uint16_t seg, uint16_t off, size_t n)
{
#ifdef __DPMI__
    memcpy(dst, (const void *)(((uintptr_t)seg << 4) + off), n);
#else
    __msdos_fromfar(dst, seg, off, n);
#endif
}

/* Finds the manager: the device header at the segment of the INT 67h
 * vector has the name EMMXXXX0 at offset 0Ah. Then gets the status
 * (40h), the version (46h) and the page frame (41h). */
int
ems_init(void)
{
    if (state)
        return state > 0 ? 0 : EMS_E_NODRIVER;
    state = -1;
    uint16_t seg;
#ifdef __DPMI__
    __dpmi_paddr v;
    if (__dpmi_get_real_mode_interrupt_vector(0x67, &v) < 0)
        return EMS_E_NODRIVER;
    seg = v.selector;
#else
    read_real(&seg, 0, 0x67 * 4 + 2, sizeof seg);
#endif
    char name[8];
    if (seg == 0)
        return EMS_E_NODRIVER;
    read_real(name, seg, 0x0a, sizeof name);
    if (memcmp(name, "EMMXXXX0", 8) != 0)
        return EMS_E_NODRIVER;
    struct eregs r = { .ax = 0x4000 };
    if (ecall(&r))
        return EMS_E_NODRIVER;
    r.ax = 0x4600;
    if (ecall(&r))
        return EMS_E_NODRIVER;
    version = r.ax & 0xff;
    r.ax = 0x4100;
    frame = ecall(&r) ? 0 : r.bx;
    state = 1;
    return 0;
}

/* Calls function ah with the registers in *r, after ems_init. */
static int
efunc(unsigned ah, struct eregs *r)
{
    int err = ems_init();
    if (err)
        return err;
    r->ax = (uint16_t)((ah << 8) | (r->ax & 0xff));
    return ecall(r);
}

/* Gives the version of function 46h, or 0. */
unsigned
ems_version(void)
{
    return ems_init() ? 0 : version;
}

/* Gives the page frame segment of function 41h. */
int
ems_frame_segment(unsigned *segment)
{
    int err = ems_init();
    if (err)
        return err;
    if (frame == 0)
        return EMS_E_SOFTWARE;
    if (segment)
        *segment = frame;
    return 0;
}

/* Gives a pointer to a physical page of the page frame. */
ems_ptr_t
ems_frame(unsigned page)
{
    if (ems_init() || frame == 0)
        return 0;
#ifdef __DPMI__
    return (void *)(((uintptr_t)frame << 4) + (uintptr_t)page * EMS_PAGE_SIZE);
#else
    return (void __far *)MK_FP(frame + page * (EMS_PAGE_SIZE / 16), 0);
#endif
}

/* Gets the free and all pages with function 42h. */
int
ems_query_free(unsigned *free_pages, unsigned *total_pages)
{
    struct eregs r = { 0 };
    int          err = efunc(0x42, &r);
    if (err)
        return err;
    if (free_pages)
        *free_pages = r.bx;
    if (total_pages)
        *total_pages = r.dx;
    return 0;
}

/* Allocates pages with function 43h. */
int
ems_alloc(unsigned pages, ems_handle_t *handle)
{
    struct eregs r = { .bx = (uint16_t)pages };
    int          err = efunc(0x43, &r);
    if (!err && handle)
        *handle = r.dx;
    return err;
}

/* Frees a handle with function 45h. */
int
ems_free(ems_handle_t handle)
{
    struct eregs r = { .dx = handle };
    return efunc(0x45, &r);
}

/* Maps a page with function 44h: AL is the physical page, BX the logical
 * page and DX the handle. */
int
ems_map(ems_handle_t handle, unsigned physical, unsigned logical)
{
    struct eregs r = { .ax = (uint8_t)physical, .bx = (uint16_t)logical, .dx = handle };
    return efunc(0x44, &r);
}

/* Changes the number of pages with function 51h. */
int
ems_realloc(ems_handle_t handle, unsigned pages)
{
    struct eregs r = { .bx = (uint16_t)pages, .dx = handle };
    return efunc(0x51, &r);
}

/* Gets the number of pages of a handle with function 4Ch. */
int
ems_handle_pages(ems_handle_t handle, unsigned *pages)
{
    struct eregs r = { .dx = handle };
    int          err = efunc(0x4c, &r);
    if (!err && pages)
        *pages = r.bx;
    return err;
}

/* Saves the page map with function 47h. */
int
ems_save_map(ems_handle_t handle)
{
    struct eregs r = { .dx = handle };
    return efunc(0x47, &r);
}

/* Restores the page map with function 48h. */
int
ems_restore_map(ems_handle_t handle)
{
    struct eregs r = { .dx = handle };
    return efunc(0x48, &r);
}

/* Gives the text of an EMS error code. */
const char *
ems_strerror(int error)
{
    switch (error) {
    case 0:
        return "no error";
    case EMS_E_NODRIVER:
        return "no expanded memory manager";
    case EMS_E_SOFTWARE:
        return "internal error of the manager";
    case EMS_E_HARDWARE:
        return "hardware error";
    case EMS_E_BUSY:
        return "manager busy";
    case EMS_E_HANDLE:
        return "handle not valid";
    case EMS_E_FUNCTION:
        return "function not valid";
    case EMS_E_NOHANDLES:
        return "no free handles";
    case EMS_E_MAP_CONTEXT:
        return "page map save or restore error";
    case EMS_E_TOO_MANY_PAGES:
        return "more pages than the total";
    case EMS_E_NOPAGES:
        return "not enough free pages";
    case EMS_E_ZERO_PAGES:
        return "request for 0 pages";
    case EMS_E_LOGICAL_PAGE:
        return "logical page not valid";
    case EMS_E_PHYSICAL_PAGE:
        return "physical page not valid";
    case EMS_E_SAVE_FULL:
        return "save area full";
    case EMS_E_ALREADY_SAVED:
        return "map already saved";
    case EMS_E_NOT_SAVED:
        return "no saved map";
    case EMS_E_SUBFUNCTION:
        return "subfunction not valid";
    default:
        return "unknown EMS error";
    }
}
