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

#include "local-os9.h"

/*
 * Sets errno to the POSIX value of the OS-9 error code and returns -1.
 */
int
__os9_error(int code)
{
    int e;

    switch (code) {
    case E_BPNUM:
        e = EBADF;
        break;
    case 200: /* E$PthFul: path table full */
        e = EMFILE;
        break;
    case E_BMODE:
    case E_PARAM:
        e = EINVAL;
        break;
    case E_MEMFUL:
    case E_NORAM:
        e = ENOMEM;
        break;
    case E_UNKSVC:
        e = ENOSYS;
        break;
    case E_FNA:
    case 164: /* E$Permit: no permission */
        e = EACCES;
        break;
    case E_BPNAM:
    case 235: /* E$BNam: bad name */
        e = ENAMETOOLONG;
        break;
    case E_PNNF:
    case 221: /* E$MNF: module not found */
        e = ENOENT;
        break;
    case E_CEF:
        e = EEXIST;
        break;
    case E_IPRCID:
        e = ESRCH;
        break;
    case E_DNE:
        e = ENOTEMPTY;
        break;
    case E_WP:
        e = EROFS;
        break;
    case E_FULL:
        e = ENOSPC;
        break;
    case E_DEVBSY:
    case E_SHARE:
    case 252: /* E$Lock: record locked */
        e = EBUSY;
        break;
    case 226: /* E$NoChld: no children */
        e = ECHILD;
        break;
    case 234: /* E$NEMod: non-executable module */
        e = ENOEXEC;
        break;
    case 240: /* E$Unit: illegal drive number */
        e = ENXIO;
        break;
    case 254: /* E$DeadLk: I/O deadlock */
        e = EDEADLK;
        break;
    default:
        e = EIO;
        break;
    }
    errno = e;
    return -1;
}
