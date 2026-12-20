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

#include "local-msdos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>

/* The names of the DOS systems, by the OEM number of INT 21h function
 * 30h. */
static const char *
dos_name(unsigned oem)
{
    switch (oem) {
    case 0x00:
        return "PC DOS";
    case 0xee:
        return "DR-DOS";
    case 0xef:
        return "Novell DOS";
    case 0xfd:
        return "FreeDOS";
    default:
        return "MS-DOS";
    }
}

/* Copy src into the field dst of struct utsname. */
static void
put_name(char *dst, const char *src)
{
    strncpy(dst, src, _SYS_NMLN - 1);
    dst[_SYS_NMLN - 1] = '\0';
}

/* Fill *u with the names of the system. The release is the DOS version.
 * The node name comes from the HOSTNAME environment variable. */
int
uname(struct utsname *u)
{
    struct __msdos_regs r = { .ax = 0x3000 };
    unsigned            major, minor, oem;
    const char         *host = getenv("HOSTNAME");

    __msdos_int21(&r);
    major = r.ax & 0xff;
    minor = (r.ax >> 8) & 0xff;
    oem = (r.bx >> 8) & 0xff;
    /* DOS 5 and later: the true version (function 3306h), which SETVER
     * does not change. */
    if (major >= 5) {
        struct __msdos_regs t = { .ax = 0x3306 };
        __msdos_int21(&t);
        if ((t.ax & 0xff) != 0xff) {
            major = t.bx & 0xff;
            minor = (t.bx >> 8) & 0xff;
        }
    }
    memset(u, 0, sizeof(*u));
    put_name(u->sysname, dos_name(oem));
    put_name(u->nodename, host && *host ? host : "localhost");
    snprintf(u->release, _SYS_NMLN, "%u.%02u", major, minor);
    put_name(u->version, "1");
#ifdef __DPMI__
    put_name(u->machine, "i386");
#else
    put_name(u->machine, "i8086");
#endif
    return 0;
}
