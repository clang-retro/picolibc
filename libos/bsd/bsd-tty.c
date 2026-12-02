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
 * Terminals on FreeBSD, NetBSD and OpenBSD. The kernel struct termios is
 * the 4.4BSD one: four 32-bit flag words, 20 control characters and the
 * two speeds as baud rates. The flag values are the 4.4BSD values. The
 * ioctl numbers are the same on the three BSDs.
 */

#include "bsd-unix.h"
#include <stdio.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define K_NCCS 20

/* _IOR, _IOW and _IO of the BSDs. */
#define K_IOR(g, n, size) (0x40000000UL | ((unsigned long)(size) << 16) | ((g) << 8) | (n))
#define K_IOW(g, n, size) (0x80000000UL | ((unsigned long)(size) << 16) | ((g) << 8) | (n))
#define K_IO(g, n)        (0x20000000UL | ((g) << 8) | (n))

struct bsd_termios {
    uint32_t      c_iflag;
    uint32_t      c_oflag;
    uint32_t      c_cflag;
    uint32_t      c_lflag;
    unsigned char c_cc[K_NCCS];
    int32_t       c_ispeed;
    int32_t       c_ospeed;
};

#define K_TIOCGETA   K_IOR('t', 19, sizeof(struct bsd_termios))
#define K_TIOCSETA   K_IOW('t', 20, sizeof(struct bsd_termios))
#define K_TIOCSETAW  K_IOW('t', 21, sizeof(struct bsd_termios))
#define K_TIOCSETAF  K_IOW('t', 22, sizeof(struct bsd_termios))
#define K_TIOCFLUSH  K_IOW('t', 16, sizeof(int))
#define K_TIOCDRAIN  K_IO('t', 94)
#define K_TIOCSTART  K_IO('t', 110)
#define K_TIOCSTOP   K_IO('t', 111)
#define K_TIOCCBRK   K_IO('t', 122)
#define K_TIOCSBRK   K_IO('t', 123)
#define K_TIOCGSID   K_IOR('t', 99, sizeof(int))
#define K_TIOCGPGRP  K_IOR('t', 119, sizeof(int))
#define K_TIOCSPGRP  K_IOW('t', 118, sizeof(int))
#define K_TIOCGWINSZ K_IOR('t', 104, 8)
#define K_TIOCSWINSZ K_IOW('t', 103, 8)

/* A flag bit in picolibc and the same flag in the kernel. */
struct flag_map {
    uint32_t pico, kern;
};

static const struct flag_map iflags[] = {
    { IGNBRK, 0x0001 },
    { BRKINT, 0x0002 },
    { IGNPAR, 0x0004 },
    { PARMRK, 0x0008 },
    { INPCK,  0x0010 },
    { ISTRIP, 0x0020 },
    { INLCR,  0x0040 },
    { IGNCR,  0x0080 },
    { ICRNL,  0x0100 },
    { IXON,   0x0200 },
    { IXOFF,  0x0400 },
    { IXANY,  0x0800 },
};

static const struct flag_map oflags[] = {
    { OPOST,  0x0001 },
    { ONLCR,  0x0002 },
    { OCRNL,  0x0010 },
    { ONOCR,  0x0020 },
    { ONLRET, 0x0040 },
};

static const struct flag_map cflags[] = {
    { CSTOPB, 0x0400 },
    { CREAD,  0x0800 },
    { PARENB, 0x1000 },
    { PARODD, 0x2000 },
    { HUPCL,  0x4000 },
    { CLOCAL, 0x8000 },
};

static const struct flag_map lflags[] = {
    { ECHOE,  0x0002     },
    { ECHOK,  0x0004     },
    { ECHO,   0x0008     },
    { ECHONL, 0x0010     },
    { ISIG,   0x0080     },
    { ICANON, 0x0100     },
    { IEXTEN, 0x0400     },
    { TOSTOP, 0x400000   },
    { NOFLSH, 0x80000000 },
};

/* The control characters: the picolibc index and the kernel index. */
static const struct flag_map ccs[] = {
    { VEOF,   0  },
    { VEOL,   1  },
    { VERASE, 3  },
    { VKILL,  5  },
    { VINTR,  8  },
    { VQUIT,  9  },
    { VSUSP,  10 },
    { VSTART, 12 },
    { VSTOP,  13 },
    { VMIN,   16 },
    { VTIME,  17 },
};

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* Change the bits of v with map, in the direction that to_kernel gives. */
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

/* Get the terminal attributes. */
int
tcgetattr(int fd, struct termios *t)
{
    struct bsd_termios k;
    size_t             i;

    if (bsd_call3(54, fd, K_TIOCGETA, &k) < 0)
        return -1;
    memset(t, 0, sizeof(*t));
    t->c_iflag = map_flags(k.c_iflag, iflags, N(iflags), 0);
    t->c_oflag = map_flags(k.c_oflag, oflags, N(oflags), 0);
    t->c_cflag = map_flags(k.c_cflag, cflags, N(cflags), 0);
    /* CSIZE is 0x300 in the kernel, CS5 to CS8 are 0 to 3 in it. */
    t->c_cflag |= (tcflag_t)(CS5 + ((k.c_cflag >> 8) & 3));
    t->c_lflag = map_flags(k.c_lflag, lflags, N(lflags), 0);
    for (i = 0; i < N(ccs); i++)
        t->c_cc[ccs[i].pico] = k.c_cc[ccs[i].kern];
    t->c_ispeed = (speed_t)k.c_ispeed;
    t->c_ospeed = (speed_t)k.c_ospeed;
    return 0;
}

/* Set the terminal attributes. */
int
tcsetattr(int fd, int act, const struct termios *t)
{
    struct bsd_termios k;
    unsigned long      req;
    size_t             i;
    unsigned           cs;

    switch (act) {
    case TCSANOW:
        req = K_TIOCSETA;
        break;
    case TCSADRAIN:
        req = K_TIOCSETAW;
        break;
    case TCSAFLUSH:
        req = K_TIOCSETAF;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    /* Keep the kernel's values for the flags and the characters that
     * picolibc does not have. */
    if (bsd_call3(54, fd, K_TIOCGETA, &k) < 0)
        return -1;
    k.c_iflag = (k.c_iflag & ~0x0fffU) | map_flags(t->c_iflag, iflags, N(iflags), 1);
    k.c_oflag = (k.c_oflag & ~0x0073U) | map_flags(t->c_oflag, oflags, N(oflags), 1);
    k.c_cflag = (k.c_cflag & ~0xff00U) | map_flags(t->c_cflag, cflags, N(cflags), 1);
    cs = (unsigned)(t->c_cflag & CSIZE);
    if (cs < CS5 || cs > CS8)
        cs = CS8;
    k.c_cflag |= (cs - CS5) << 8;
    k.c_lflag = (k.c_lflag & ~0x8040059eU) | map_flags(t->c_lflag, lflags, N(lflags), 1);
    for (i = 0; i < N(ccs); i++)
        k.c_cc[ccs[i].kern] = t->c_cc[ccs[i].pico];
    k.c_ispeed = (int32_t)(t->c_ispeed ? t->c_ispeed : t->c_ospeed);
    k.c_ospeed = (int32_t)t->c_ospeed;
    return (int)bsd_call3(54, fd, req, &k);
}

/* Wait until all output is sent. */
int
tcdrain(int fd)
{
    return (int)bsd_call3(54, fd, K_TIOCDRAIN, 0);
}

/* Send a break for 0.4 seconds. */
int
tcsendbreak(int fd, int duration)
{
    struct timespec t = { 0, 400000000 };
    (void)duration;
    if (bsd_call3(54, fd, K_TIOCSBRK, 0) < 0)
        return -1;
    nanosleep(&t, NULL);
    return (int)bsd_call3(54, fd, K_TIOCCBRK, 0);
}

/* Stop or start the output or the input. */
int
tcflow(int fd, int action)
{
    struct termios t;
    unsigned char  c;
    switch (action) {
    case TCOOFF:
        return (int)bsd_call3(54, fd, K_TIOCSTOP, 0);
    case TCOON:
        return (int)bsd_call3(54, fd, K_TIOCSTART, 0);
    case TCIOFF:
    case TCION:
        if (tcgetattr(fd, &t) < 0)
            return -1;
        c = t.c_cc[action == TCIOFF ? VSTOP : VSTART];
        return write(fd, &c, 1) == 1 ? 0 : -1;
    default:
        errno = EINVAL;
        return -1;
    }
}

/* Discard the input, the output or both. */
int
tcflush(int fd, int queue)
{
    int k;
    switch (queue) {
    case TCIFLUSH:
        k = 1; /* FREAD */
        break;
    case TCOFLUSH:
        k = 2; /* FWRITE */
        break;
    case TCIOFLUSH:
        k = 3;
        break;
    default:
        errno = EINVAL;
        return -1;
    }
    return (int)bsd_call3(54, fd, K_TIOCFLUSH, &k);
}

/* Return the session of the terminal. */
pid_t
tcgetsid(int fd)
{
    int32_t sid;
    if (bsd_call3(54, fd, K_TIOCGSID, &sid) < 0)
        return -1;
    return (pid_t)sid;
}

/* Return the foreground process group of the terminal. */
pid_t
tcgetpgrp(int fd)
{
    int32_t pgrp;
    if (bsd_call3(54, fd, K_TIOCGPGRP, &pgrp) < 0)
        return -1;
    return (pid_t)pgrp;
}

/* Set the foreground process group of the terminal. */
int
tcsetpgrp(int fd, pid_t pgrp)
{
    int32_t k = (int32_t)pgrp;
    return (int)bsd_call3(54, fd, K_TIOCSPGRP, &k);
}

/* Get the window size of the terminal. */
int
tcgetwinsize(int fd, struct winsize *w)
{
    unsigned short k[4];
    if (bsd_call3(54, fd, K_TIOCGWINSZ, k) < 0)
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
    return (int)bsd_call3(54, fd, K_TIOCSWINSZ, k);
}

/* Return the path of the subsidiary device of the pseudo-terminal
 * manager fd. */
char *
ptsname(int fd)
{
    static char buf[32];
#if defined(__FreeBSD__)
    /* TIOCGPTN gives the unit number of /dev/pts. */
    int n;
    if (bsd_call3(54, fd, K_IOR('t', 15, sizeof(int)), &n) < 0)
        return NULL;
    snprintf(buf, sizeof(buf), "/dev/pts/%d", n);
    return buf;
#elif defined(__NetBSD__)
    /* TIOCPTSNAME fills a struct ptmget: two descriptors and two names
     * of 16 bytes. The second name is the subsidiary. */
    struct {
        int  cfd, sfd;
        char cn[16], sn[16];
    } pm;
    if (bsd_call3(54, fd, K_IOR('t', 72, sizeof(pm)), &pm) < 0)
        return NULL;
    pm.sn[sizeof(pm.sn) - 1] = '\0';
    strcpy(buf, pm.sn);
    return buf;
#else
    (void)fd;
    (void)buf;
    errno = ENOTTY;
    return NULL;
#endif
}

/* Unlock the subsidiary device of the pseudo-terminal manager fd. The
 * BSDs do not lock it. */
int
unlockpt(int fd)
{
    return isatty(fd) ? 0 : -1;
}
