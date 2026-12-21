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

/*
 * getentropy for the UNIX layers (IRIX, Solaris and the BSDs): read the
 * bytes from /dev/urandom, or from /dev/random on a system without it.
 * arc4random (and thus C++'s std::random_device on the BSDs) gets its
 * seed here. The kernels of the older releases have no getentropy or
 * getrandom call, but each has one of the two devices.
 */

#include "local-unix.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

int
getentropy(void *buffer, size_t length)
{
    static const char * const devices[] = { "/dev/urandom", "/dev/random" };
    unsigned char            *p = buffer;
    size_t                    i;
    int                       fd = -1;

    if (length > 256) {
        errno = EIO;
        return -1;
    }
    for (i = 0; i < sizeof(devices) / sizeof(devices[0]) && fd < 0; i++)
        fd = open(devices[i], O_RDONLY);
    if (fd < 0) {
        errno = ENOSYS;
        return -1;
    }
    while (length > 0) {
        ssize_t n = read(fd, p, length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            close(fd);
            errno = EIO;
            return -1;
        }
        p += n;
        length -= (size_t)n;
    }
    close(fd);
    return 0;
}
