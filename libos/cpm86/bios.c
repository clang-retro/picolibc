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

/* <cpm.h>: bdos_es(), cpm_farcopy(), bios() and biosh(). */

#include "local-cpm86.h"
#include <string.h>

/* Call the BDOS and return a full address: ES:BX on CP/M-86, HL on
 * CP/M-80. */
uint32_t
bdos_es(int fn, unsigned dx)
{
#ifdef __CPM86__
    return __cpm_bdos_es((unsigned)fn & 0xff, dx);
#else
    return __cpm_call(5, (unsigned)fn & 0xff, dx);
#endif
}

/* Copy n bytes from a full address that bdos_es() returned to dst. */
void *
cpm_farcopy(void *dst, uint32_t src, unsigned n)
{
#ifdef __CPM86__
    __cpm_farcopy(dst, CPM_OFF(src), CPM_SEG(src), n);
    return dst;
#else
    return memcpy(dst, (const void *)(uintptr_t)CPM_OFF(src), n);
#endif
}

/* Call BIOS entry point fn with BC (CX) = bc and DE (DX) = de. Returns HL
 * (BX) when hl is set, else A (AX on CP/M-86). */
static unsigned
bios_call(int fn, unsigned bc, unsigned de, int hl)
{
#ifdef __CPM86__
    /* CP/M-86 1.1 and CP/M-86 Plus: BDOS function 50 returns the BIOS
     * result in AX and BX. */
    struct cpm_biosd d;
    d.func = (uint8_t)fn;
    d.cx = (uint16_t)bc;
    d.dx = (uint16_t)de;
    if (hl)
        return CPM_OFF(__cpm_bdos_es(BDOS_BIOS, __CPM_PTR(&d)));
    return __cpm_bdos(BDOS_BIOS, __CPM_PTR(&d));
#else
    uint16_t r;
    if ((__cpm_version & 0xff) >= 0x30) {
        /* CP/M 3: BDOS function 50 with a BIOS parameter block, which
         * selects the right bank for the disk functions. */
        struct cpm_biospb pb;
        pb.func = (uint8_t)fn;
        pb.a = (uint8_t)bc;
        pb.bc = (uint16_t)bc;
        pb.de = (uint16_t)de;
        pb.hl = 0;
        r = __cpm_call(5, BDOS_BIOS, __CPM_PTR(&pb));
    } else {
        /* CP/M 2.2: the word at 0001h is the address of the warm start
         * entry, the second entry of the jump vector. */
        uint16_t wboot = (uint16_t)(__cpm_base_page[1] | (__cpm_base_page[2] << 8));
        r = __cpm_call((uint16_t)(wboot + 3 * (fn - BIOS_WBOOT)), bc, de);
    }
    return hl ? r : __cpm_call_a;
#endif
}

/* Call a BIOS entry point and return A (AX on CP/M-86). */
unsigned
bios(int fn, unsigned bc, unsigned de)
{
    return bios_call(fn, bc, de, 0);
}

/* Call a BIOS entry point and return HL (BX on CP/M-86). */
unsigned
biosh(int fn, unsigned bc, unsigned de)
{
    return bios_call(fn, bc, de, 1);
}
