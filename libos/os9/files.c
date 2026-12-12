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
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Deletes the file at path.
 */
int
unlink(const char *path)
{
    struct __os9_regs r = { .d0 = OS9_WRITE, .a0 = (void *)path };
    int               err = __OS9_CALL(I_Delete, r);
    return err ? __os9_error(err) : 0;
}

/*
 * Deletes the empty directory at path. OS-9 deletes a directory as a file
 * once its directory attribute is off; the RBF manager refuses one with
 * entries in it.
 */
int
rmdir(const char *path)
{
    struct __os9_regs r = { .d0 = OS9_WRITE | OS9_DIR, .a0 = (void *)path };
    int               err = __OS9_CALL(I_Open, r);
    if (err)
        return __os9_error(err);
    int fd = (unsigned short)r.d0;
    /* SS_Attr: d2 holds the new attributes, without the directory bit. */
    struct __os9_regs s = { .d0 = fd, .d1 = 0x1C,
                            .d2 = OS9_ATTR_OREAD | OS9_ATTR_OWRITE };
    err = __OS9_CALL(I_SetStt, s);
    struct __os9_regs c = { .d0 = fd };
    __OS9_CALL(I_Close, c);
    if (err)
        return __os9_error(err);
    return unlink(path);
}

/*
 * Makes the directory path.
 */
int
mkdir(const char *path, mode_t mode)
{
    unsigned a = OS9_ATTR_DIR | OS9_ATTR_OREAD | OS9_ATTR_OWRITE | OS9_ATTR_OEXEC;
    if (mode & (S_IROTH | S_IXOTH))
        a |= OS9_ATTR_PREAD | OS9_ATTR_PEXEC;
    if (mode & S_IWOTH)
        a |= OS9_ATTR_PWRITE;
    struct __os9_regs r = { .d0 = OS9_WRITE, .d1 = a, .a0 = (void *)path };
    int               err = __OS9_CALL(I_MakDir, r);
    return err ? __os9_error(err) : 0;
}

/*
 * Makes path the current data directory.
 */
int
chdir(const char *path)
{
    struct __os9_regs r = { .d0 = OS9_READ, .a0 = (void *)path };
    int               err = __OS9_CALL(I_ChgDir, r);
    return err ? __os9_error(err) : 0;
}

/*
 * Tests if path can be opened in the given mode.
 */
int
access(const char *path, int mode)
{
    unsigned a = 0;
    if (mode & R_OK)
        a |= OS9_READ;
    if (mode & W_OK)
        a |= OS9_WRITE;
    if (mode & X_OK)
        a |= OS9_EXEC;
    struct __os9_regs r = { .d0 = a, .a0 = (void *)path };
    int               err = __OS9_CALL(I_Open, r);
    if (err == E_FNA && !(mode & X_OK)) {
        /* A directory: open it as one. */
        r = (struct __os9_regs) { .d0 = a | OS9_DIR, .a0 = (void *)path };
        err = __OS9_CALL(I_Open, r);
    }
    if (err)
        return __os9_error(err);
    struct __os9_regs c = { .d0 = (unsigned short)r.d0 };
    __OS9_CALL(I_Close, c);
    return 0;
}
