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

#include "local-xbox.h"

/* errno for an NT status value. */
int
__xbox_error(__xbox_status status)
{
    int e;
    switch ((unsigned long)status) {
    case 0xC000000FUL: /* STATUS_NO_SUCH_FILE */
    case 0xC0000034UL: /* STATUS_OBJECT_NAME_NOT_FOUND */
    case 0xC000003AUL: /* STATUS_OBJECT_PATH_NOT_FOUND */
    case 0x80000006UL: /* STATUS_NO_MORE_FILES */
        e = ENOENT;
        break;
    case 0xC0000033UL: /* STATUS_OBJECT_NAME_INVALID */
    case 0xC000000DUL: /* STATUS_INVALID_PARAMETER */
        e = EINVAL;
        break;
    case 0xC0000035UL: /* STATUS_OBJECT_NAME_COLLISION */
        e = EEXIST;
        break;
    case 0xC0000022UL: /* STATUS_ACCESS_DENIED */
    case 0xC0000043UL: /* STATUS_SHARING_VIOLATION */
    case 0xC0000056UL: /* STATUS_DELETE_PENDING */
    case 0xC0000121UL: /* STATUS_CANNOT_DELETE */
        e = EACCES;
        break;
    case 0xC0000008UL: /* STATUS_INVALID_HANDLE */
        e = EBADF;
        break;
    case 0xC0000017UL: /* STATUS_NO_MEMORY */
    case 0xC000009AUL: /* STATUS_INSUFFICIENT_RESOURCES */
        e = ENOMEM;
        break;
    case 0xC000007FUL: /* STATUS_DISK_FULL */
        e = ENOSPC;
        break;
    case 0xC00000BAUL: /* STATUS_FILE_IS_A_DIRECTORY */
        e = EISDIR;
        break;
    case 0xC0000103UL: /* STATUS_NOT_A_DIRECTORY */
        e = ENOTDIR;
        break;
    case 0xC0000101UL: /* STATUS_DIRECTORY_NOT_EMPTY */
        e = ENOTEMPTY;
        break;
    case 0xC0000002UL: /* STATUS_NOT_IMPLEMENTED */
    case 0xC00000BBUL: /* STATUS_NOT_SUPPORTED */
        e = ENOSYS;
        break;
    default:
        e = EIO;
        break;
    }
    errno = e;
    return -1;
}
