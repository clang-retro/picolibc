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

#include "svr4.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

/*
 * Terminals on IRIX and Solaris. The kernel struct termios has four
 * 32-bit flag words and the control characters. The flag values are the
 * SVR4 values. IRIX uses other values for IEXTEN, TOSTOP and the VEOF and
 * VEOL characters. The speed is a code in the CBAUD bits of c_cflag.
 */

#if SVR4_IRIX
#define K_NCCS       23
#define K_VEOF       16
#define K_VEOL       17
#define K_IEXTEN     0000400
#define K_TOSTOP     0100000
#define K_CBAUDEX    0010000
#define K_TIOCGPGRP  0x40047477
#define K_TIOCSPGRP  0x80047476
#define K_TIOCGWINSZ 0x40087468
#define K_TIOCSWINSZ 0x80087467
#else
#define K_NCCS       19
#define K_VEOF       4
#define K_VEOL       5
#define K_IEXTEN     0100000
#define K_TOSTOP     0000400
#define K_CBAUDEX    0x200000
#define K_TIOCGPGRP  0x7414
#define K_TIOCSPGRP  0x7415
#define K_TIOCGWINSZ 0x5468
#define K_TIOCSWINSZ 0x5467
#endif
#define K_TIOCGSID 0x7416

#define K_TCSBRK   0x5405
#define K_TCXONC   0x5406
#define K_TCFLSH   0x5407
#define K_TCGETS   0x540d
#define K_TCSETS   0x540e
#define K_TCSETSW  0x540f
#define K_TCSETSF  0x5410

#define K_CBAUD    0017
#define K_CSIZE    0060

struct svr4_termios {
    uint32_t      c_iflag;
    uint32_t      c_oflag;
    uint32_t      c_cflag;
    uint32_t      c_lflag;
    unsigned char c_cc[K_NCCS];
};

/* A flag bit in picolibc and the same flag in the kernel. */
struct flag_map {
    uint32_t pico, kern;
};

static const struct flag_map iflags[] = {
    { BRKINT, 0000002 },
    { ICRNL,  0000400 },
    { IGNBRK, 0000001 },
    { IGNCR,  0000200 },
    { IGNPAR, 0000004 },
    { INLCR,  0000100 },
    { INPCK,  0000020 },
    { ISTRIP, 0000040 },
    { IXANY,  0004000 },
    { IXOFF,  0010000 },
    { IXON,   0002000 },
    { PARMRK, 0000010 },
};

static const struct flag_map oflags[] = {
    { OPOST,  0000001 },
    { ONLCR,  0000004 },
    { OCRNL,  0000010 },
    { ONOCR,  0000020 },
    { ONLRET, 0000040 },
    { OFDEL,  0000200 },
    { OFILL,  0000100 },
    { NL1,    0000400 },
    { CR1,    0001000 },
    { CR2,    0002000 },
    { TAB1,   0004000 },
    { TAB2,   0010000 },
    { BS1,    0020000 },
    { VT1,    0040000 },
    { FF1,    0100000 },
};

static const struct flag_map cflags[] = {
    { CSTOPB, 0000100 },
    { CREAD,  0000200 },
    { PARENB, 0000400 },
    { PARODD, 0001000 },
    { HUPCL,  0002000 },
    { CLOCAL, 0004000 },
};

static const struct flag_map lflags[] = {
    { ECHO,   0000010  },
    { ECHOE,  0000020  },
    { ECHOK,  0000040  },
    { ECHONL, 0000100  },
    { ICANON, 0000002  },
    { IEXTEN, K_IEXTEN },
    { ISIG,   0000001  },
    { NOFLSH, 0000200  },
    { TOSTOP, K_TOSTOP },
};

/* The control characters: the picolibc index and the kernel index. VMIN
 * and VTIME come last, because they share places with VEOF and VEOL on
 * Solaris. */
static const struct flag_map ccs[] = {
    { VINTR,  0      },
    { VQUIT,  1      },
    { VERASE, 2      },
    { VKILL,  3      },
    { VSTART, 8      },
    { VSTOP,  9      },
    { VSUSP,  10     },
    { VEOF,   K_VEOF },
    { VEOL,   K_VEOL },
    { VMIN,   4      },
    { VTIME,  5      },
};

/* The baud rates of the speed codes. */
static const speed_t speeds[] = {
    0, 50, 75, 110, 134, 150, 200, 300, 600, 1200, 1800, 2400, 4800, 9600, 19200, 38400,
};

/* The baud rates of the CBAUDEX speed codes 1 to 4. */
static const speed_t xspeeds[] = { 57600, 115200, 230400, 460800 };

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* Change the bits of v with map, in the direction that `to_kernel` gives. */
static uint32_t
map_flags(uint32_t v, const struct flag_map *map, size_t n, int to_kernel)
{
    uint32_t r = 0;
    size_t   i;
    for (i = 0; i < n; i++) {
        uint32_t from = to_kernel ? map[i].pico : map[i].kern;
        uint32_t to = to_kernel ? map[i].kern : map[i].pico;
        if ((v & from) == from)
            r |= to;
    }
    return r;
}

/* Return the kernel speed code for a baud rate, or -1. */
static long
speed_code(speed_t s)
{
    size_t i;
    for (i = 0; i < N(speeds); i++)
        if (speeds[i] == s)
            return (long)i;
    for (i = 0; i < N(xspeeds); i++)
        if (xspeeds[i] == s)
            return (long)(K_CBAUDEX | (i + 1));
    return -1;
}

/* Return the baud rate for the speed bits of a kernel c_cflag. */
static speed_t
speed_rate(uint32_t cflag)
{
    uint32_t code = cflag & K_CBAUD;
    if (cflag & K_CBAUDEX)
        return code >= 1 && code <= N(xspeeds) ? xspeeds[code - 1] : 0;
    return speeds[code];
}

/* Get the terminal attributes. */
int
tcgetattr(int fd, struct termios *t)
{
    struct svr4_termios k;
    size_t              i;

    if (svr4_call3(SYS_ioctl, fd, K_TCGETS, &k) < 0)
        return -1;
    memset(t, 0, sizeof(*t));
    t->c_iflag = map_flags(k.c_iflag, iflags, N(iflags), 0);
    t->c_oflag = map_flags(k.c_oflag, oflags, N(oflags), 0);
    t->c_cflag = map_flags(k.c_cflag, cflags, N(cflags), 0);
    t->c_cflag |= (tcflag_t)(CS5 + ((k.c_cflag & K_CSIZE) >> 4));
    t->c_lflag = map_flags(k.c_lflag, lflags, N(lflags), 0);
    for (i = 0; i < N(ccs); i++)
        t->c_cc[ccs[i].pico] = k.c_cc[ccs[i].kern];
    t->c_ispeed = t->c_ospeed = speed_rate(k.c_cflag);
    return 0;
}

/* Set the terminal attributes. */
int
tcsetattr(int fd, int act, const struct termios *t)
{
    struct svr4_termios k;
    long                code, req;
    size_t              i;
    unsigned            cs;

    switch (act) {
    case TCSANOW:
        req = K_TCSETS;
        break;
    case TCSADRAIN:
        req = K_TCSETSW;
        break;
    case TCSAFLUSH:
        req = K_TCSETSF;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    code = speed_code(t->c_ospeed);
    if (code < 0) {
        errno = EINVAL;
        return -1;
    }
    /* Keep the kernel's values for the characters picolibc does not
     * have. */
    if (svr4_call3(SYS_ioctl, fd, K_TCGETS, &k) < 0)
        return -1;
    k.c_iflag = map_flags(t->c_iflag, iflags, N(iflags), 1);
    k.c_oflag = map_flags(t->c_oflag, oflags, N(oflags), 1);
    k.c_cflag = map_flags(t->c_cflag, cflags, N(cflags), 1) | (uint32_t)code;
    cs = (unsigned)(t->c_cflag & CSIZE);
    if (cs < CS5 || cs > CS8)
        cs = CS8;
    k.c_cflag |= (cs - CS5) << 4;
    k.c_lflag = map_flags(t->c_lflag, lflags, N(lflags), 1);
    /* On Solaris VMIN and VTIME share places with VEOF and VEOL: use the
     * values for the mode the terminal will be in. */
    for (i = 0; i < N(ccs); i++) {
        if (K_VEOF == 4 && (ccs[i].pico == VMIN || ccs[i].pico == VTIME) && (t->c_lflag & ICANON))
            continue;
        if (K_VEOF == 4 && (ccs[i].pico == VEOF || ccs[i].pico == VEOL) && !(t->c_lflag & ICANON))
            continue;
        k.c_cc[ccs[i].kern] = t->c_cc[ccs[i].pico];
    }
    return (int)svr4_call3(SYS_ioctl, fd, req, &k);
}

/* Wait until all output is sent. */
int
tcdrain(int fd)
{
    return (int)svr4_call3(SYS_ioctl, fd, K_TCSBRK, 1);
}

/* Send a break. */
int
tcsendbreak(int fd, int duration)
{
    (void)duration;
    return (int)svr4_call3(SYS_ioctl, fd, K_TCSBRK, 0);
}

/* Stop or start the output or the input. */
int
tcflow(int fd, int action)
{
    long k;
    switch (action) {
    case TCOOFF:
        k = 0;
        break;
    case TCOON:
        k = 1;
        break;
    case TCIOFF:
        k = 2;
        break;
    case TCION:
        k = 3;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    return (int)svr4_call3(SYS_ioctl, fd, K_TCXONC, k);
}

/* Discard the input, the output or both. */
int
tcflush(int fd, int queue)
{
    if (queue < TCIFLUSH || queue > TCIOFLUSH) {
        errno = EINVAL;
        return -1;
    }
    return (int)svr4_call3(SYS_ioctl, fd, K_TCFLSH, queue - 1);
}

/* Return the session of the terminal. */
pid_t
tcgetsid(int fd)
{
    int32_t sid;
    if (svr4_call3(SYS_ioctl, fd, K_TIOCGSID, &sid) < 0)
        return -1;
    return (pid_t)sid;
}

/* Return the foreground process group of the terminal. */
pid_t
tcgetpgrp(int fd)
{
    int32_t pgrp;
    if (svr4_call3(SYS_ioctl, fd, K_TIOCGPGRP, &pgrp) < 0)
        return -1;
    return (pid_t)pgrp;
}

/* Set the foreground process group of the terminal. */
int
tcsetpgrp(int fd, pid_t pgrp)
{
    int32_t k = (int32_t)pgrp;
    return (int)svr4_call3(SYS_ioctl, fd, K_TIOCSPGRP, &k);
}

/* Get the window size of the terminal. */
int
tcgetwinsize(int fd, struct winsize *w)
{
    unsigned short k[4];
    if (svr4_call3(SYS_ioctl, fd, K_TIOCGWINSZ, k) < 0)
        return -1;
    w->ws_row = k[0];
    w->ws_col = k[1];
    return 0;
}

/* Set the window size of the terminal. */
int
tcsetwinsize(int fd, const struct winsize *w)
{
    unsigned short k[4] = { w->ws_row, w->ws_col, 0, 0 };
    return (int)svr4_call3(SYS_ioctl, fd, K_TIOCSWINSZ, k);
}

/* Return the path of the subsidiary device of the pseudo-terminal
 * manager open on fd. */
char *
ptsname(int fd)
{
    static char buf[32];
    struct stat st;
    unsigned    minor;

    if (fstat(fd, &st) < 0 || !S_ISCHR(st.st_mode))
        return NULL;
#if SVR4_IRIX
    /* /dev/ptc gives the manager; the subsidiary is /dev/ttyq<minor>. */
    minor = (unsigned)(st.st_rdev & 0x3ffff);
    snprintf(buf, sizeof(buf), "/dev/ttyq%u", minor);
#else
    /* ISPTM checks that fd is a manager. The subsidiary is
     * /dev/pts/<minor>. */
    if (svr4_call3(SYS_ioctl, fd, ('P' << 8) | 1, 0) < 0)
        return NULL;
    minor = (unsigned)(st.st_rdev & 0x3ffff);
    snprintf(buf, sizeof(buf), "/dev/pts/%u", minor);
#endif
    return buf;
}

/* Unlock the subsidiary device of the pseudo-terminal manager fd. */
int
unlockpt(int fd)
{
#if SVR4_IRIX
    return isatty(fd) ? 0 : -1;
#else
    /* UNLKPT */
    return (int)svr4_call3(SYS_ioctl, fd, ('P' << 8) | 2, 0);
#endif
}
