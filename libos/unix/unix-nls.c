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

#include "local-unix.h"
#include <fcntl.h>
#include <fmtmsg.h>
#include <nl_types.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <utmpx.h>

/*
 * Message catalogues, fmtmsg and the user accounting database.
 */

/* The handle that catopen gives. There are no catalogue files. */
static char cat_handle;

/* Open a message catalogue. */
nl_catd
catopen(const char *name, int flag)
{
    (void)name;
    (void)flag;
    return (nl_catd)&cat_handle;
}

/* Return message n of set from the catalogue: always the default s. */
char *
catgets(nl_catd cat, int set, int n, const char *s)
{
    (void)cat;
    (void)set;
    (void)n;
    return (char *)s;
}

/* Close a message catalogue. */
int
catclose(nl_catd cat)
{
    if (cat != (nl_catd)&cat_handle) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

/* Write one formatted message line to fd. Returns 0, or -1 on error. */
static int
fmt_write(int fd, const char *label, int sev, const char *text, const char *action,
          const char *tag)
{
    static const char * const sevs[] = { NULL, "HALT", "ERROR", "WARNING", "INFO" };
    char                      msg[1024];
    size_t                    n = 0;

    msg[0] = '\0';
    if (label)
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "%s: ", label);
    if (sev > 0 && sev <= MM_INFO && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "%s: ", sevs[sev]);
    else if (sev > MM_INFO && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "SEV=%d: ", sev);
    if (text && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "%s", text);
    if (action && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "\nTO FIX: %s", action);
    if (tag && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, " %s", tag);
    if (n >= sizeof(msg) - 1)
        n = sizeof(msg) - 2;
    msg[n++] = '\n';
    return write(fd, msg, n) == (ssize_t)n ? 0 : -1;
}

/* Write a message to standard error (MM_PRINT) and to the console
 * (MM_CONSOLE). */
int
fmtmsg(long class, const char *label, int sev, const char *text, const char *action,
       const char *tag)
{
    int bad = 0, tries = 0;
    if (class & MM_PRINT) {
        tries++;
        if (fmt_write(2, label, sev, text, action, tag) < 0)
            bad |= 1;
    }
    if (class & MM_CONSOLE) {
        int fd = open("/dev/console", O_WRONLY | O_NOCTTY);
        tries++;
        if (fd < 0 || fmt_write(fd, label, sev, text, action, tag) < 0)
            bad |= 2;
        if (fd >= 0)
            close(fd);
    }
    if (!tries)
        return MM_OK;
    if (bad == 3 || (bad && tries == 1))
        return MM_NOTOK;
    if (bad == 1)
        return MM_NOMSG;
    if (bad == 2)
        return MM_NOCON;
    return MM_OK;
}

/* The user accounting database is empty: the systems keep it in
 * different formats. */

/* Go to the start of the database. */
void
setutxent(void)
{
}

/* Close the database. */
void
endutxent(void)
{
}

/* Return the next entry: there are none. */
struct utmpx *
getutxent(void)
{
    return NULL;
}

/* Find an entry by its ID: there are none. */
struct utmpx *
getutxid(const struct utmpx *u)
{
    (void)u;
    return NULL;
}

/* Find an entry by its line: there are none. */
struct utmpx *
getutxline(const struct utmpx *u)
{
    (void)u;
    return NULL;
}

/* Write an entry: the database cannot be changed. */
struct utmpx *
pututxline(const struct utmpx *u)
{
    (void)u;
    errno = EPERM;
    return NULL;
}
