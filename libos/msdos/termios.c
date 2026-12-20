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
 * The terminal calls of DOS. The terminal is the console (CON). DOS reads
 * the console a line at a time, with its own line editing: that is the
 * canonical mode (ICANON). Without ICANON, read() takes the keys one at a
 * time with INT 21h functions 06h, 07h and 08h, and obeys ECHO, ICRNL,
 * ISIG, VMIN and VTIME. With ISIG, DOS sees Ctrl-C (function 08h), which
 * makes SIGINT. The other flags are kept but have no effect.
 */

#include "local-msdos.h"
#include <string.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* The settings of the console. */
static struct termios tty = {
    .c_iflag = ICRNL | IXON,
    .c_oflag = OPOST | ONLCR,
    .c_cflag = CS8 | CREAD | CLOCAL,
    .c_lflag = ECHO | ECHOE | ECHOK | ICANON | ISIG | IEXTEN,
    .c_cc = { [VEOF] = 0x1a,
             [VEOL] = 0,
             [VERASE] = 8,
             [VINTR] = 3,
             [VKILL] = 0x1b,
             [VMIN] = 1,
             [VQUIT] = 0x1c,
             [VSTART] = 0x11,
             [VSTOP] = 0x13,
             [VSUSP] = 0x1a,
             [VTIME] = 0 },
    .c_ispeed = B9600,
    .c_ospeed = B9600,
};

/* Tells if fd is the console: a device with the console input bit (IOCTL
 * function 4400h). */
static int
is_console(int fd)
{
    if (__MSDOS_FDOPS_FD(fd) || fd < 0)
        return 0;
    struct __msdos_regs r = { .ax = 0x4400, .bx = (uint16_t)fd };
    if (__msdos_int21(&r))
        return 0;
    return (r.dx & 0x81) == 0x81;
}

/* Checks that fd is a terminal. Returns 0, or -1 with errno. */
static int
check_tty(int fd)
{
    if (__MSDOS_FDOPS_FD(fd)) {
        errno = ENOTTY;
        return -1;
    }
    int d = __msdos_isdevice(fd);
    if (d < 0)
        return -1;
    if (!d) {
        errno = ENOTTY;
        return -1;
    }
    return 0;
}

/* Tells if a key waits (function 0Bh). */
static int
key_ready(void)
{
    struct __msdos_regs r = { .ax = 0x0b00 };
    __msdos_int21(&r);
    return (r.ax & 0xff) != 0;
}

/* The time in hundredths of a second, for VTIME. */
static long
centiseconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)(ts.tv_sec * 100 + ts.tv_nsec / 10000000L);
}

/* Waits up to deciseconds tenths of a second for a key. Returns 1 if a
 * key waits. */
static int
wait_key(unsigned deciseconds)
{
    long end = centiseconds() + (long)deciseconds * 10;
    while (!key_ready()) {
        if (centiseconds() >= end)
            return 0;
    }
    return 1;
}

/* Reads one key, with Ctrl-C checks (08h) or without (07h). */
static char
get_key(void)
{
    struct __msdos_regs r = { .ax = (tty.c_lflag & ISIG) ? 0x0800 : 0x0700 };
    __msdos_int21(&r);
    return (char)(r.ax & 0xff);
}

/* Writes c to the screen (function 02h). */
static void
put_char(char c)
{
    struct __msdos_regs r = { .ax = 0x0200, .dx = (uint8_t)c };
    __msdos_int21(&r);
}

/* The read of the console without ICANON. Returns the bytes read, or -2
 * when fd is not the console or ICANON is set (then read() reads it as a
 * file). */
static ssize_t
tty_read(int fd, void *buf, size_t count)
{
    char    *p = buf;
    size_t   got = 0;
    unsigned vmin = tty.c_cc[VMIN], vtime = tty.c_cc[VTIME];

    if ((tty.c_lflag & ICANON) || !is_console(fd))
        return -2;
    while (got < count) {
        if (got >= vmin && (vmin > 0 || got > 0 || vtime == 0)) {
            /* Enough bytes: take only the keys that wait. */
            if (!key_ready())
                break;
        } else if (vtime > 0 && (vmin == 0 || got > 0)) {
            /* A timer: on the whole read when VMIN is 0, else between
             * the bytes. */
            if (!wait_key(vtime))
                break;
        }
        char c = get_key();
        if (c == '\r' && (tty.c_iflag & ICRNL))
            c = '\n';
        else if (c == '\n' && (tty.c_iflag & INLCR))
            c = '\r';
        if (tty.c_lflag & ECHO) {
            if (c == '\n')
                put_char('\r');
            put_char(c);
        }
        p[got++] = c;
    }
    return (ssize_t)got;
}

/* Gets the settings of the terminal fd. */
int
tcgetattr(int fd, struct termios *t)
{
    if (check_tty(fd) < 0)
        return -1;
    *t = tty;
    return 0;
}

/* Sets the settings of the terminal fd. With TCSAFLUSH, the keys that
 * wait are discarded. */
int
tcsetattr(int fd, int act, const struct termios *t)
{
    if (check_tty(fd) < 0)
        return -1;
    if (act != TCSANOW && act != TCSADRAIN && act != TCSAFLUSH) {
        errno = EINVAL;
        return -1;
    }
    if (act == TCSAFLUSH)
        tcflush(fd, TCIFLUSH);
    tty = *t;
    __msdos_tty_read = tty_read;
    return 0;
}

/* Waits until the output is sent. DOS writes at once. */
int
tcdrain(int fd)
{
    return check_tty(fd);
}

/* Stops or starts the output or the input. The console has no flow
 * control, so this only checks fd. */
int
tcflow(int fd, int action)
{
    if (check_tty(fd) < 0)
        return -1;
    if (action != TCOOFF && action != TCOON && action != TCIOFF && action != TCION) {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

/* Discards the input that was not read (INT 21h function 0Ch). The output
 * has no buffer. */
int
tcflush(int fd, int queue)
{
    if (check_tty(fd) < 0)
        return -1;
    if (queue != TCIFLUSH && queue != TCOFLUSH && queue != TCIOFLUSH) {
        errno = EINVAL;
        return -1;
    }
    if (queue != TCOFLUSH && is_console(fd)) {
        struct __msdos_regs r = { .ax = 0x0c00 };
        __msdos_int21(&r);
    }
    return 0;
}

/* Sends a break. The console has none. */
int
tcsendbreak(int fd, int duration)
{
    (void)duration;
    return check_tty(fd);
}

/* The session of the terminal: this program. */
pid_t
tcgetsid(int fd)
{
    if (check_tty(fd) < 0)
        return -1;
    return getpid();
}
