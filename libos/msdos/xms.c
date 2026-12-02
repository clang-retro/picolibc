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

/* The XMS client of <xms.h>. A 16-bit program calls the entry point of
 * the driver with a far call (farcall.S). A 32-bit program calls it with
 * DPMI function 0301h, and copies data through the transfer buffer. */

#include "local-msdos.h"
#include <string.h>
#include <xms.h>
#ifdef __DPMI__
#include <dpmi.h>
#else
#include <i86.h>
#endif

/* The registers of an XMS call. Only the low 16 bits are used in a 16-bit
 * program. ds 0 is the data segment of the program. */
struct xregs {
    uint32_t ax, bx, cx, dx, si;
    uint16_t ds;
};

#ifndef __DPMI__
struct __msdos_iregs {
    uint16_t ax, bx, cx, dx, si, di, ds, es, flags, bp;
};

void __msdos_intr(unsigned intno, struct __msdos_iregs *r);
void __msdos_farcall(uint32_t entry, struct __msdos_iregs *r);
#endif

/* The state of the driver: 0 not looked for, 1 found, -1 not found. */
static signed char state;
/* The entry point of the driver, as segment:offset. */
static uint32_t    entry;
/* The XMS version, the driver revision and the HMA flag of function 00h. */
static uint16_t    version, revision, hma;

#ifndef __DPMI__
/* Gives the value of the DS register. */
static uint16_t
data_segment(void)
{
    uint16_t ds;
    __asm__("movw %%ds, %0" : "=r"(ds));
    return ds;
}

/* Gives the real-mode address of p as segment:offset. */
static uint32_t
real_address(const void *p)
{
    uint16_t seg = __MSDOS_SEG(p);
    if (seg == 0)
        seg = data_segment();
    return ((uint32_t)seg << 16) | __MSDOS_OFF(p);
}
#endif

/* Calls the driver with the registers in *r, and puts the result
 * registers in *r. Gives the AX value of the result. */
static uint16_t
xcall(struct xregs *r)
{
#ifdef __DPMI__
    __dpmi_regs d;
    memset(&d, 0, sizeof d);
    d.d.eax = r->ax;
    d.d.ebx = r->bx;
    d.d.ecx = r->cx;
    d.d.edx = r->dx;
    d.d.esi = r->si;
    d.x.ds = r->ds ? r->ds : __dpmi_tb_seg;
    d.x.cs = (uint16_t)(entry >> 16);
    d.x.ip = (uint16_t)entry;
    if (__dpmi_simulate_real_mode_procedure_retf(&d) < 0) {
        r->ax = 0;
        r->bx = XMS_E_DRIVER;
        return 0;
    }
    r->ax = d.d.eax;
    r->bx = d.d.ebx;
    r->cx = d.d.ecx;
    r->dx = d.d.edx;
#else
    struct __msdos_iregs i;
    memset(&i, 0, sizeof i);
    i.ax = (uint16_t)r->ax;
    i.bx = (uint16_t)r->bx;
    i.cx = (uint16_t)r->cx;
    i.dx = (uint16_t)r->dx;
    i.si = (uint16_t)r->si;
    i.ds = r->ds ? r->ds : data_segment();
    i.es = i.ds;
    __msdos_farcall(entry, &i);
    r->ax = i.ax;
    r->bx = i.bx;
    r->cx = i.cx;
    r->dx = i.dx;
#endif
    return (uint16_t)r->ax;
}

/* Calls function ah with the registers in *r. Gives 0 if AX is not 0
 * after the call, else the error code in BL. */
static int
xfunc(unsigned ah, struct xregs *r)
{
    int err = xms_init();
    if (err)
        return err;
    r->ax = (uint32_t)ah << 8;
    if (xcall(r))
        return 0;
    return (r->bx & 0xff) ? (int)(r->bx & 0xff) : XMS_E_DRIVER;
}

/* Finds the driver with INT 2Fh, functions 4300h and 4310h, and gets its
 * version with function 00h. */
int
xms_init(void)
{
    if (state)
        return state > 0 ? 0 : XMS_E_NODRIVER;
    state = -1;
#ifdef __DPMI__
    if (__dpmi_tb_alloc() < 0)
        return XMS_E_NODRIVER;
    __dpmi_regs d;
    memset(&d, 0, sizeof d);
    d.x.ax = 0x4300;
    if (__dpmi_int(0x2f, &d) < 0 || d.h.al != 0x80)
        return XMS_E_NODRIVER;
    memset(&d, 0, sizeof d);
    d.x.ax = 0x4310;
    if (__dpmi_int(0x2f, &d) < 0)
        return XMS_E_NODRIVER;
    entry = ((uint32_t)d.x.es << 16) | d.x.bx;
#else
    struct __msdos_iregs i;
    memset(&i, 0, sizeof i);
    i.ax = 0x4300;
    i.ds = i.es = data_segment();
    __msdos_intr(0x2f, &i);
    if ((i.ax & 0xff) != 0x80)
        return XMS_E_NODRIVER;
    memset(&i, 0, sizeof i);
    i.ax = 0x4310;
    i.ds = i.es = data_segment();
    __msdos_intr(0x2f, &i);
    entry = ((uint32_t)i.es << 16) | i.bx;
#endif
    if (entry == 0)
        return XMS_E_NODRIVER;
    struct xregs r = { 0 };
    xcall(&r);
    version = (uint16_t)r.ax;
    revision = (uint16_t)r.bx;
    hma = (uint16_t)r.dx;
    state = 1;
    return 0;
}

/* Gives the XMS version of function 00h, or 0. */
unsigned
xms_version(void)
{
    return xms_init() ? 0 : version;
}

/* Gives the driver revision of function 00h, or 0. */
unsigned
xms_driver_revision(void)
{
    return xms_init() ? 0 : revision;
}

/* Gives the HMA flag of function 00h. */
int
xms_hma_exists(void)
{
    return xms_init() ? 0 : hma != 0;
}

/* Gives 1 if the 32-bit functions of XMS 3.0 can be used. */
static int
super(void)
{
#ifdef __DPMI__
    return version >= 0x0300;
#else
    return 0;
#endif
}

/* Gets the free memory with function 08h, or 88h for XMS 3.0. BL is set
 * to 0 first because some drivers do not set it when they are
 * successful. A0h (no free memory) is not an error here. */
int
xms_query_free(unsigned long *largest_kb, unsigned long *total_kb)
{
    int err = xms_init();
    if (err)
        return err;
    struct xregs r = { 0 };
    r.ax = super() ? 0x8800 : 0x0800;
    xcall(&r);
    unsigned bl = r.bx & 0xff;
    if (bl >= 0x80 && bl != XMS_E_NOMEM)
        return (int)bl;
    if (!super()) {
        r.ax &= 0xffff;
        r.dx &= 0xffff;
    }
    if (largest_kb)
        *largest_kb = bl ? 0 : r.ax;
    if (total_kb)
        *total_kb = bl ? 0 : r.dx;
    return 0;
}

/* Allocates a block with function 09h, or 89h for XMS 3.0. */
int
xms_alloc(unsigned long kb, xms_handle_t *handle)
{
    struct xregs r = { .dx = kb };
    int          err = xms_init();
    if (err)
        return err;
    if (!super() && kb > 0xffff)
        return XMS_E_NOMEM;
    err = xfunc(super() ? 0x89 : 0x09, &r);
    if (!err && handle)
        *handle = (xms_handle_t)r.dx;
    return err;
}

/* Frees a block with function 0Ah. */
int
xms_free(xms_handle_t handle)
{
    struct xregs r = { .dx = handle };
    return xfunc(0x0a, &r);
}

/* Changes the size of a block with function 0Fh, or 8Fh for XMS 3.0. */
int
xms_realloc(xms_handle_t handle, unsigned long kb)
{
    struct xregs r = { .bx = kb, .dx = handle };
    int          err = xms_init();
    if (err)
        return err;
    if (!super() && kb > 0xffff)
        return XMS_E_NOMEM;
    return xfunc(super() ? 0x8f : 0x0f, &r);
}

/* Locks a block with function 0Ch. The address is in DX:BX. */
int
xms_lock(xms_handle_t handle, unsigned long *physical)
{
    struct xregs r = { .dx = handle };
    int          err = xfunc(0x0c, &r);
    if (!err && physical)
        *physical = ((unsigned long)(r.dx & 0xffff) << 16) | (r.bx & 0xffff);
    return err;
}

/* Unlocks a block with function 0Dh. */
int
xms_unlock(xms_handle_t handle)
{
    struct xregs r = { .dx = handle };
    return xfunc(0x0d, &r);
}

/* Gets the data of a block with function 0Eh, or 8Eh for XMS 3.0. */
int
xms_handle_info(xms_handle_t handle, unsigned *lock_count, unsigned *free_handles,
                unsigned long *kb)
{
    struct xregs r = { .dx = handle };
    int          err = xms_init();
    if (err)
        return err;
    if (super()) {
        err = xfunc(0x8e, &r);
        if (err)
            return err;
        if (lock_count)
            *lock_count = (r.bx >> 8) & 0xff;
        if (free_handles)
            *free_handles = r.cx & 0xffff;
        if (kb)
            *kb = r.dx;
        return 0;
    }
    err = xfunc(0x0e, &r);
    if (err)
        return err;
    if (lock_count)
        *lock_count = (r.bx >> 8) & 0xff;
    if (free_handles)
        *free_handles = r.bx & 0xff;
    if (kb)
        *kb = r.dx & 0xffff;
    return 0;
}

/* Moves memory with function 0Bh. DS:SI points to the request. A 32-bit
 * program copies the request into the transfer buffer. */
int
xms_move(const struct xms_move *move)
{
    int err = xms_init();
    if (err)
        return err;
#ifdef __DPMI__
    memcpy(__dpmi_tb, move, sizeof *move);
    struct xregs r = { .si = 0, .ds = __dpmi_tb_seg };
#else
    uint32_t     a = real_address(move);
    struct xregs r = { .si = (uint16_t)a, .ds = (uint16_t)(a >> 16) };
#endif
    return xfunc(0x0b, &r);
}

#ifdef __DPMI__
/* The data part of the transfer buffer: after the move request. */
#define DATA_OFFSET 16
#define CHUNK       (__DPMI_TB_SIZE - DATA_OFFSET)
#else
/* The largest move in one call: a normalized huge pointer has an offset
 * of at most 15, so 32 KiB always fits in its segment. */
#define CHUNK       0x8000u
#endif

/* Moves n bytes (n even) between program memory at p and the block. to
 * is 1 to move to the block, 0 to move from it. */
static int
copy_even(xms_handle_t handle, unsigned long offset, char *p, unsigned long n, int to)
{
    while (n) {
        unsigned long   len = n > CHUNK ? CHUNK : n;
        struct xms_move m;
        m.length = len;
#ifdef __DPMI__
        unsigned long conv = ((unsigned long)__dpmi_tb_seg << 16) | DATA_OFFSET;
        if (to)
            memcpy(__dpmi_tb + DATA_OFFSET, p, len);
#else
        unsigned long conv = real_address(p);
#endif
        if (to) {
            m.src_handle = 0;
            m.src_offset = conv;
            m.dst_handle = handle;
            m.dst_offset = offset;
        } else {
            m.src_handle = handle;
            m.src_offset = offset;
            m.dst_handle = 0;
            m.dst_offset = conv;
        }
        int err = xms_move(&m);
        if (err)
            return err;
#ifdef __DPMI__
        if (!to)
            memcpy(p, __dpmi_tb + DATA_OFFSET, len);
#endif
        p += len;
        offset += len;
        n -= len;
    }
    return 0;
}

/* Copies the even part, then the last byte through a 2-byte window at an
 * even offset. A block has a size in KiB, so the window is in the block. */
static int
copy(xms_handle_t handle, unsigned long offset, char *p, unsigned long n, int to)
{
    int err = xms_init();
    if (err)
        return err;
    err = copy_even(handle, offset, p, n & ~1UL, to);
    if (err || !(n & 1))
        return err;
    unsigned long last = offset + n - 1;
    char          window[2];
    err = copy_even(handle, last & ~1UL, window, 2, 0);
    if (err)
        return err;
    if (to) {
        window[last & 1] = p[n - 1];
        return copy_even(handle, last & ~1UL, window, 2, 1);
    }
    p[n - 1] = window[last & 1];
    return 0;
}

/* Copies n bytes from src to the block. */
int
xms_copy_to(xms_handle_t handle, unsigned long offset, const void *src, unsigned long n)
{
    return copy(handle, offset, (char *)src, n, 1);
}

/* Copies n bytes from the block to dst. */
int
xms_copy_from(void *dst, xms_handle_t handle, unsigned long offset, unsigned long n)
{
    return copy(handle, offset, (char *)dst, n, 0);
}

/* Enables the A20 line with function 05h. */
int
xms_a20_enable(void)
{
    struct xregs r = { 0 };
    return xfunc(0x05, &r);
}

/* Disables the A20 line with function 06h. */
int
xms_a20_disable(void)
{
    struct xregs r = { 0 };
    return xfunc(0x06, &r);
}

/* Queries the A20 line with function 07h. AX 0 and BL 0 is "disabled". */
int
xms_a20_query(int *enabled)
{
    int err = xms_init();
    if (err)
        return err;
    struct xregs r = { .ax = 0x0700 };
    uint16_t     ax = xcall(&r);
    if (!ax && (r.bx & 0xff))
        return (int)(r.bx & 0xff);
    if (enabled)
        *enabled = ax != 0;
    return 0;
}

/* Allocates the HMA with function 01h. */
int
xms_hma_request(unsigned bytes)
{
    struct xregs r = { .dx = bytes };
    return xfunc(0x01, &r);
}

/* Frees the HMA with function 02h. */
int
xms_hma_release(void)
{
    struct xregs r = { 0 };
    return xfunc(0x02, &r);
}

/* Allocates a UMB with function 10h. The segment is in BX and the size in
 * DX. After an error, DX is the size of the largest free UMB. */
int
xms_umb_alloc(unsigned paragraphs, unsigned *segment, unsigned *size)
{
    struct xregs r = { .dx = paragraphs };
    int          err = xfunc(0x10, &r);
    if (!err && segment)
        *segment = r.bx & 0xffff;
    if ((!err || err == XMS_E_UMB_SMALLER) && size)
        *size = r.dx & 0xffff;
    return err;
}

/* Frees a UMB with function 11h. */
int
xms_umb_free(unsigned segment)
{
    struct xregs r = { .dx = segment };
    return xfunc(0x11, &r);
}

/* Gives the text of an XMS error code. */
const char *
xms_strerror(int error)
{
    switch (error) {
    case 0:
        return "no error";
    case XMS_E_NODRIVER:
        return "no XMS driver";
    case XMS_E_NOTIMPL:
        return "function not implemented";
    case XMS_E_VDISK:
        return "VDISK device installed";
    case XMS_E_A20:
        return "A20 error";
    case XMS_E_DRIVER:
        return "driver error";
    case XMS_E_FATAL:
        return "unrecoverable driver error";
    case XMS_E_NOHMA:
        return "HMA does not exist";
    case XMS_E_HMA_USED:
        return "HMA in use";
    case XMS_E_HMA_SIZE:
        return "request less than HMAMIN";
    case XMS_E_HMA_NOT_ALLOC:
        return "HMA not allocated";
    case XMS_E_A20_ON:
        return "A20 still enabled";
    case XMS_E_NOMEM:
        return "no free extended memory";
    case XMS_E_NOHANDLES:
        return "no free handles";
    case XMS_E_HANDLE:
        return "handle not valid";
    case XMS_E_SRC_HANDLE:
        return "source handle not valid";
    case XMS_E_SRC_OFFSET:
        return "source offset not valid";
    case XMS_E_DST_HANDLE:
        return "destination handle not valid";
    case XMS_E_DST_OFFSET:
        return "destination offset not valid";
    case XMS_E_LENGTH:
        return "length not valid";
    case XMS_E_OVERLAP:
        return "bad overlap";
    case XMS_E_PARITY:
        return "parity error";
    case XMS_E_NOT_LOCKED:
        return "block not locked";
    case XMS_E_LOCKED:
        return "block locked";
    case XMS_E_LOCK_OVERFLOW:
        return "lock count overflow";
    case XMS_E_LOCK_FAILED:
        return "lock failed";
    case XMS_E_UMB_SMALLER:
        return "smaller UMB available";
    case XMS_E_NOUMB:
        return "no UMB available";
    case XMS_E_UMB_SEGMENT:
        return "UMB segment not valid";
    default:
        return "unknown XMS error";
    }
}
