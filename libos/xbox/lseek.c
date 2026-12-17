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
#include <unistd.h>

off_t
lseek(int fd, off_t offset, int whence)
{
    struct __xbox_fd *f = __xbox_fd(fd);
    if (!f)
        return -1;
    if (f->flags & (__XBOX_FD_CONSOLE | __XBOX_FD_DIR)) {
        errno = ESPIPE;
        return -1;
    }
    struct __xbox_io_status iosb;
    int64_t                 base = 0;
    __xbox_status           s;
    switch (whence) {
    case SEEK_SET:
        break;
    case SEEK_CUR:
        s = NtQueryInformationFile(f->handle, &iosb, &base, sizeof(base),
                                   __XBOX_FILE_POSITION_INFO);
        if (!__XBOX_SUCCESS(s))
            return __xbox_error(s);
        break;
    case SEEK_END: {
        struct __xbox_network_open_info info;
        s = NtQueryInformationFile(f->handle, &iosb, &info, sizeof(info),
                                   __XBOX_FILE_NETWORK_OPEN_INFO);
        if (!__XBOX_SUCCESS(s))
            return __xbox_error(s);
        base = info.end_of_file;
        break;
    }
    default:
        errno = EINVAL;
        return -1;
    }
    int64_t pos = base + (int64_t)offset;
    if (pos < 0) {
        errno = EINVAL;
        return -1;
    }
    s = NtSetInformationFile(f->handle, &iosb, &pos, sizeof(pos), __XBOX_FILE_POSITION_INFO);
    if (!__XBOX_SUCCESS(s))
        return __xbox_error(s);
    if ((off_t)pos != pos) {
        errno = EOVERFLOW;
        return -1;
    }
    return (off_t)pos;
}
