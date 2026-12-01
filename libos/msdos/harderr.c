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

/* The critical error handler (INT 24h) of _harderr and harderr, and the
 * Ctrl-Break handler (INT 23h) of ctrlbrk.
 *
 * DOS calls INT 24h on its own stack, thus SS is not DGROUP while the
 * handler of the program runs: as in an interrupt function, the handler
 * must not give the address of a local variable to other functions in
 * the tiny, small and medium models. _hardresume and _hardretn go back to
 * the interrupt function with longjmp. _hardretn uses the "fail" action of
 * DOS 3.1 and later: the DOS call that caused the error returns with the
 * carry flag set and error 83 (fail on INT 24h).
 *
 * DOS calls INT 23h on the stack of the program. When the handler of
 * ctrlbrk returns 0, the INT 23h handler that was there before (normally
 * that of DOS) ends the program. */

#include "local-msdos.h"
#include <dos.h>
#include <setjmp.h>

#ifndef __WINDOWS__

typedef void(__interrupt __far *intr_handler)();

/* The handlers of the program: one of the two forms. */
static void(__far *msc_handler)(unsigned, unsigned, unsigned __far *);
static int          (*bor_handler)(int, int, int, int);

/* The way back from _hardresume and _hardretn, and their result. */
static jmp_buf      back;
static volatile int result;

/* INT 24h: call the handler of the program and give DOS its result in
 * AL. DOS gives the error in AX and DI, and the device header in BP:SI. */
static void __interrupt __far
on_critical(union INTPACK r)
{
    if (!setjmp(back)) {
        if (msc_handler) {
            result = _HARDERR_ABORT;
            msc_handler(r.w.ax, r.w.di, (unsigned __far *)MK_FP(r.w.bp, r.w.si));
        } else
            result = bor_handler(r.w.di, r.w.ax, r.w.bp, r.w.si);
    }
    r.w.ax = (r.w.ax & 0xff00) | (result & 0xff);
}

/* Make HANDLER the critical error handler, in the form of Microsoft C. */
void
_harderr(void(__far *handler)(unsigned, unsigned, unsigned __far *))
{
    msc_handler = handler;
    bor_handler = 0;
    _dos_setvect(0x24, on_critical);
}

/* Make HANDLER the critical error handler, in the form of Borland C. It
 * returns _HARDERR_IGNORE, _HARDERR_RETRY or _HARDERR_ABORT. */
void
harderr(int (*handler)(int, int, int, int))
{
    bor_handler = handler;
    msc_handler = 0;
    _dos_setvect(0x24, on_critical);
}

/* From the critical error handler: give RESULT (_HARDERR_IGNORE,
 * _HARDERR_RETRY, _HARDERR_ABORT or _HARDERR_FAIL) to DOS. */
void
_hardresume(int result_)
{
    result = result_;
    longjmp(back, 1);
}

/* From the critical error handler: make the DOS call fail and go back to
 * the program. ERROR is not given to the program (see above). */
void
_hardretn(int error)
{
    (void)error;
    result = _HARDERR_FAIL;
    longjmp(back, 1);
}

/* Borland's name of _hardresume. */
void
hardresume(int axret)
{
    _hardresume(axret);
}

/* Borland's name of _hardretn. */
void
hardretn(int retn)
{
    _hardretn(retn);
}

/* The handler of ctrlbrk, and the INT 23h handler before it. */
static int          (*break_handler)(void);
static intr_handler old_break;

/* INT 23h: continue when the handler of the program returns nonzero, or
 * go on to the handler before it, which ends the program. */
static void __interrupt __far
on_break(void)
{
    if (!break_handler())
        _chain_intr(old_break);
}

/* Make HANDLER the Ctrl-Break handler. */
void
ctrlbrk(int (*handler)(void))
{
    break_handler = handler;
    if (!old_break)
        old_break = _dos_getvect(0x23);
    _dos_setvect(0x23, on_break);
}

#endif
