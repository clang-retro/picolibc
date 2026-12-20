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
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

/*
 * The system log. The systems have different log daemons and sockets,
 * so this library writes each message to the console (/dev/console),
 * and to standard error with LOG_PERROR.
 */

static const char *log_ident;
static int         log_opt;
static int         log_mask = 0xff;
static int         log_fd = -1;

/* Open the console for the log. DOS has no system console apart from the
 * screen of the program, so on DOS the log is the file that the SYSLOG
 * environment variable names. With no SYSLOG, the messages are lost. */
static void
log_open(void)
{
    if (log_fd < 0) {
#ifdef __MSDOS__
        const char *path = getenv("SYSLOG");
        if (path && *path)
            log_fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0666);
#else
        log_fd = open("/dev/console", O_WRONLY | O_NOCTTY | O_NONBLOCK);
#endif
        if (log_fd >= 0)
            fcntl(log_fd, F_SETFD, FD_CLOEXEC);
    }
}

/* Set the name, the options and the default facility of the messages. */
void
openlog(const char *ident, int opt, int facility)
{
    log_ident = ident;
    log_opt = opt;
    /* The console has no facilities. */
    (void)facility;
    if (opt & LOG_NDELAY)
        log_open();
}

/* Close the log. */
void
closelog(void)
{
    if (log_fd >= 0)
        close(log_fd);
    log_fd = -1;
}

/* Set the priorities that are logged. Returns the old mask. A zero mask
 * does not change the mask. */
int
setlogmask(int mask)
{
    int old = log_mask;
    if (mask)
        log_mask = mask;
    return old;
}

/* Write a message to the log. %m in the format is the message of errno. */
void
syslog(int pri, const char *fmt, ...)
{
    char        msg[1024], fmt2[512];
    size_t      n = 0;
    int         e = errno;
    va_list     ap;
    const char *f;
    char       *o;

    if (!(log_mask & LOG_MASK(LOG_PRI(pri))))
        return;
    /* Change %m to the errno message. */
    for (f = fmt, o = fmt2; *f && o < fmt2 + sizeof(fmt2) - 1; f++) {
        if (f[0] == '%' && f[1] == 'm') {
            const char *s = strerror(e);
            while (*s && o < fmt2 + sizeof(fmt2) - 1) {
                if (*s == '%' && o < fmt2 + sizeof(fmt2) - 2)
                    *o++ = '%';
                *o++ = *s++;
            }
            f++;
        } else {
            *o++ = *f;
            if (f[0] == '%' && f[1] == '%' && o < fmt2 + sizeof(fmt2) - 1)
                *o++ = *++f;
        }
    }
    *o = '\0';
    if (log_ident)
        n = (size_t)snprintf(msg, sizeof(msg), "%s", log_ident);
    if ((log_opt & LOG_PID) && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, "[%ld]", (long)getpid());
    if (n && n < sizeof(msg))
        n += (size_t)snprintf(msg + n, sizeof(msg) - n, ": ");
    va_start(ap, fmt);
    if (n < sizeof(msg))
        n += (size_t)vsnprintf(msg + n, sizeof(msg) - n, fmt2, ap);
    va_end(ap);
    if (n >= sizeof(msg) - 1)
        n = sizeof(msg) - 2;
    msg[n++] = '\n';
    if (log_opt & LOG_PERROR)
        write(2, msg, n);
    log_open();
    if (log_fd >= 0)
        write(log_fd, msg, n);
    errno = e;
}
