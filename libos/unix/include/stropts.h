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

#ifndef _STROPTS_H_
#define _STROPTS_H_

#include <sys/cdefs.h>
#include <sys/ioctl.h>

_BEGIN_STD_C

/*
 * STREAMS. IRIX and Solaris have STREAMS; on the BSD systems the calls
 * fail with ENOSYS.
 */

/* A buffer of getmsg and putmsg. */
struct strbuf {
    int   maxlen; /* size of buf */
    int   len;    /* number of bytes in buf */
    char *buf;    /* the data */
};

#define RS_HIPRI  0x01 /* a high priority message */
#define MSG_HIPRI 0x01
#define MSG_ANY   0x02
#define MSG_BAND  0x04
#define MORECTL   1
#define MOREDATA  2

int fattach(int, const char *);
int fdetach(const char *);
int getmsg(int, struct strbuf * __restrict, struct strbuf * __restrict, int * __restrict);
int getpmsg(int, struct strbuf * __restrict, struct strbuf * __restrict, int * __restrict,
            int * __restrict);
int isastream(int);
int putmsg(int, const struct strbuf *, const struct strbuf *, int);
int putpmsg(int, const struct strbuf *, const struct strbuf *, int, int);

_END_STD_C

#endif /* _STROPTS_H_ */
