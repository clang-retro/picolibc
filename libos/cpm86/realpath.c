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

#include "local-cpm86.h"
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* The canonical name of a path: "B:NAME.TYP", with the drive and in upper
 * case, or "B:" for a drive. A device name is given back in upper case.
 * The file must exist, as POSIX requires. */
char *
realpath(const char * restrict path, char * restrict resolved)
{
    char out[16];
    int  drive = __cpm_drive_path(path);
    if (drive >= 0) {
        out[2] = '\0';
    } else if (__cpm_device_name(path) != __CPM_DEV_NONE) {
        for (int i = 0; i < 5; i++)
            out[i] = (char)(path[i] >= 'a' && path[i] <= 'z' ? path[i] - ('a' - 'A') : path[i]);
    } else {
        struct __cpm_fcb fcb;
        struct stat      st;
        if (__cpm_parse_name(&fcb, path, 0) < 0 || stat(path, &st) < 0)
            return NULL;
        drive = fcb.dr;
        __cpm_fcb_name(out + 2, fcb.name);
    }
    if (drive >= 0) {
        out[0] = (char)('A' - 1 + (drive ? drive : __cpm_current_drive()));
        out[1] = ':';
    }
    size_t len = strlen(out) + 1;
    if (resolved == NULL) {
        resolved = malloc(len);
        if (resolved == NULL)
            return NULL;
    }
    memcpy(resolved, out, len);
    return resolved;
}
