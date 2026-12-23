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

#ifndef _LOCAL_MSDOS_H_
#define _LOCAL_MSDOS_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
/* Both targets: the i386 build does not have the i8086 machine headers. */
#include "../../libc/machine/i8086/sys/fdops.h"

#ifdef __DPMI__
/* 32-bit DOS: flat protected mode under a DPMI DOS extender (DOS/32A).
 * The extender takes the DOS calls with pointers in DS:EDX, DS:ESI and
 * ES:EDI, where DS and ES are the flat data selector. Thus a pointer goes
 * to DOS as a 32-bit offset, and ds and es are not used. */
struct __msdos_regs {
    uint32_t ax, bx, cx, dx, si, di;
    uint16_t ds, es;
};
#define __MSDOS_SEG(p) ((uint16_t)0)
#define __MSDOS_OFF(p) ((uint32_t)(uintptr_t)(const void *)(p))
/* There are no far or huge pointers: all memory is in the flat segment. */
#define __far
#define __huge
#else
/* Registers for a DOS call (INT 21h). A ds or es of 0 means the data
 * segment (DGROUP). On return es holds the ES that DOS returned. */
struct __msdos_regs {
    uint16_t ax, bx, cx, dx, si, di, ds, es;
};
#endif

/* The offset and segment of a pointer to pass to DOS. With near data
 * pointers the segment is DGROUP, given as 0. A far pointer as an integer
 * is segment:offset; a huge pointer as an integer is its linear address,
 * given to DOS normalized (offset 0 to 15). */
#if defined(__DPMI__)
/* See above. */
#elif defined(__HUGE__)
#define __MSDOS_SEG(p) ((uint16_t)((uint32_t)(const void *)(p) >> 4))
#define __MSDOS_OFF(p) ((uint16_t)((uint32_t)(const void *)(p) & 15))
#elif defined(__COMPACT__) || defined(__LARGE__)
#define __MSDOS_SEG(p) ((uint16_t)((uint32_t)(const void *)(p) >> 16))
#define __MSDOS_OFF(p) ((uint16_t)(uint32_t)(const void *)(p))
#else
#define __MSDOS_SEG(p) ((uint16_t)0)
#define __MSDOS_OFF(p) ((uint16_t)(uintptr_t)(const void *)(p))
#endif

/* The most bytes one DOS read or write moves: a normalized huge pointer's
 * offset leaves this much room in its segment. */
#define __MSDOS_MAX_IO 0xfff0

/* The process kernel of clang-retro/dos-sdk (kernel.c). In 16-bit DOS it
 * is the resident KERNEL.COM; in 32-bit DOS it is part of the library
 * (dpmi/kernel32.c). The constants are those of kernel/kernel.h in
 * dos-sdk. */
#if defined(__MSDOS__) && (defined(__I86__) || defined(__DPMI__)) && !defined(__WINDOWS__) \
    && !defined(__OS2__)
#define __MSDOS_KERNEL   1
#define __MSDOS_KMUX     0xcb /* AH of INT 2Fh */
#define __MSDOS_KFORK    0x03 /* the functions */
#define __MSDOS_KEXIT    0x04
#define __MSDOS_KWAIT    0x05
#define __MSDOS_KYIELD   0x06
#define __MSDOS_KPIPE    0x07
#define __MSDOS_KSIGINIT 0x08
#define __MSDOS_KKILL    0x09
#define __MSDOS_KSETPGID 0x0a
#define __MSDOS_KGETPGID 0x0b
#define __MSDOS_KEXEC    0x0c
#define __MSDOS_KEBUSY   1 /* the errors */
#define __MSDOS_KENOXMS  2
#define __MSDOS_KENOMEM  3
#define __MSDOS_KEAGAIN  4
#define __MSDOS_KECHILD  5
#define __MSDOS_KEINVAL  6
#define __MSDOS_KESRCH   7
#define __MSDOS_KEMFILE  8
#define __MSDOS_KEINTR   9
#define __MSDOS_KEPERM   10
extern pid_t         __msdos_kpid, __msdos_kppid;
extern unsigned char __msdos_ksession;
int                  __msdos_kernel(void);
int                  __msdos_kernel_session(void);
int                  __msdos_kernel_call(unsigned fn, uint16_t *bx, uint16_t *cx, uint16_t *dx);
void                 __msdos_kernel_yield(void);
void                 __msdos_kernel_die(int sig) __attribute__((__noreturn__));
#ifdef __DPMI__
/* The kernel of 32-bit DOS (dpmi/kernel32.c). __msdos_k32_start starts a
 * session and returns 0, or an error of the kernel. __msdos_k32_call is a
 * kernel call: it returns AX, or minus an error of the kernel. It is a
 * weak reference, so that only the programs that start a session link
 * the kernel. */
int __msdos_k32_start(void);
int __msdos_k32_call(unsigned fn, uint16_t *bx, uint16_t *cx, uint16_t *dx)
    __attribute__((__weak__));
/* Set by the kernel when a session starts: the end of a process
 * (_exit.c), and the DOS calls that the kernel serves (dpmi/int21.c), which
 * returns -1 for a call that goes to DOS. */
extern void (*__msdos_k32_exit)(int status);
extern int  (*__msdos_k32_dos)(struct __msdos_regs *r);
/* Returns the end of the pipe that handle FD is (0 read, 1 write), or -1
 * when it is not a pipe end. */
int         __msdos_k32_pipe_end(int fd);
#endif
#endif

/* Call INT 21h with *r and store the result registers back. Returns the
 * carry flag: nonzero when DOS reports an error, whose code is then in ax. */
int                           __msdos_int21(struct __msdos_regs *r);

/* The signal check after each DOS call (sigcore.c). __msdos_sig_check is
 * nonzero when a signal waits or a timer runs; then __msdos_int21 calls
 * __msdos_sig_poller, which delivers the signals. The poller is set by
 * the first signal call, so a program with no signals does not link the
 * signal code. */
extern volatile unsigned char __msdos_sig_check;
extern void                   (*__msdos_sig_poller)(void);
/* The number of signal handlers that ran: the sleep calls return EINTR
 * when it changes. */
extern volatile unsigned      __msdos_sig_count;
/* Set __msdos_sig_poller (sigcore.c). */
void                          __msdos_sig_init(void);

/* The thread switch (thread.c) that the sleep calls use, or NULL. */
extern void                   (*__msdos_yield_hook)(void);

/* The read of the console without ICANON (termios.c), or NULL. */
extern ssize_t                (*__msdos_tty_read)(int fd, void *buf, size_t count);

/* Copy n bytes from seg:off to dst. */
void                          __msdos_fromfar(void *dst, uint16_t seg, uint16_t off, size_t n);

/* DOS memory of paras paragraphs, from dosmem.c: its segment, or 0. */
uint16_t                      __msdos_alloc_paras(uint16_t paras);

/* DOS function 48h, giving the memory after the heap back to DOS when
 * needed (dosmem.c). Returns 0 and the segment in *seg, or the DOS error
 * code and the largest free block in *seg. */
unsigned                      __msdos_allocmem(uint16_t paras, uint16_t *seg);

/* Give the memory after the heap back to DOS, for a child program. */
void                          __msdos_release_memory(void);

/* The file of program NAME in BUF: with .COM or .EXE when NAME has no
 * extension and, with SEARCH, from the current directory or the PATH.
 * Returns 0, or -1 with errno set. */
int             __msdos_find_program(char *buf, size_t size, const char *name, int search);
/* Run program PATH with the command tail TAIL (a length byte, at most
 * 126 bytes, a CR) and the environment ENVP (environ when null). */
int             __msdos_exec(int mode, const char *path, const char *tail, char             *const envp[]);
/* Make the command tail of ARGV in TAIL (128 bytes): spawn.c. Returns 0,
 * or -1 with E2BIG. */
int             __msdos_make_tail(char *tail, char             *const argv[]);
/* Record a program that posix_spawn ran to its end without the process
 * kernel, with wait status STATUS: waitpid.c. Returns a process ID for
 * waitpid, or -1 when the table is full. */
pid_t           __msdos_spawn_done(int status);

/* Segment of the program segment prefix. */
extern uint16_t __msdos_psp;
/* The stack top that crt0 found, in the small and medium models. */
extern uint16_t __msdos_stack_top;

#ifdef __DPMI__
/* Call INT 31h (the DPMI host) with *r, as __msdos_int21 calls DOS. */
int             __dpmi_int31(struct __msdos_regs *r);
/* The selector of the PSP, which DOS/32A gives the program in ES. */
extern uint16_t __msdos_psp_sel;
/* The transfer buffer: DOS memory for the DOS calls that the extender
 * does not translate. Its real-mode segment, and its flat address. */
#define __DPMI_TB_SIZE 4096
extern uint16_t __dpmi_tb_seg;
extern char    *__dpmi_tb;
/* Allocates the transfer buffer the first time. Gives 0, or -1. */
int             __dpmi_tb_alloc(void);
#endif

/* Open PATH with the FLAGS of open, the DOS sharing mode SHARE and the
 * MODE of a new file (open.c). */
int           __msdos_open(const char *path, int flags, int share, int mode);
/* The permission bits that new files do not get (umask). */
extern mode_t __msdos_umask;

/* The free memory of the heap of malloc (heapwalk.c): all the bytes,
 * the largest block, and how many blocks of size bytes fit. */
void          __msdos_heap_stats(size_t size, size_t *total, size_t *largest, unsigned *count);

/* Set errno from a DOS error code and return -1. */
int           __msdos_error(uint16_t code);

/* Whether a handle is a character device (console, printer, NUL). */
int           __msdos_isdevice(int fd);

/* Per-handle state that DOS does not keep. DOS has 20 handles per
 * program by default. */
#define __MSDOS_MAX_FD    32
#define __MSDOS_FD_APPEND 0x01 /* O_APPEND: seek to the end before writes. */
#define __MSDOS_FD_TEXT   0x02 /* O_TEXT: CR LF line ends, Ctrl-Z ends. */
#define __MSDOS_FD_EOF    0x04 /* A text read reached Ctrl-Z. */
extern uint8_t __msdos_fd_flags[__MSDOS_MAX_FD];
static inline int
__msdos_fdflags(int fd)
{
    return fd >= 0 && fd < __MSDOS_MAX_FD ? __msdos_fd_flags[fd] : 0;
}
static inline void
__msdos_set_fdflags(int fd, int flags)
{
    if (fd >= 0 && fd < __MSDOS_MAX_FD)
        __msdos_fd_flags[fd] = flags;
}

/* The DOS clock as seconds since 1970 (local time taken as UTC) and
 * hundredths of a second. */
void           __msdos_time(int64_t *sec, uint16_t *centi);
/* __msdos_time at startup, in hundredths of a second. */
extern int64_t __msdos_start_centi;

#include <time.h>
time_t       __msdos_mktime(const struct tm *tm);

/* Heap bounds. crt0 defines __heap_start after the stack, or after the
 * program with far data pointers; startup sets the heap's base from it, and
 * its end from the memory DOS gave the program. */
extern char  __msdos_heap_start[] __asm__("___heap_start");
extern char *__msdos_heap_base;
extern char *__msdos_brk;
extern char *__msdos_heap_end;

void         __msdos_start(void);

#ifdef __WINDOWS__
/* 16-bit Windows: the task's handles from InitTask, and the KERNEL
 * functions the C library uses. INT 21h works for files and the clock as
 * in DOS; memory comes from Windows. */
extern uint16_t __win16_hinstance;
extern uint16_t __win16_hprevinstance;
extern uint16_t __win16_cmdshow;
/* The command line (the PSP's command tail, NUL-terminated) for WinMain. */
extern char     __win16_cmdline[128];

#define __WIN16_API __far __pascal
uint16_t __WIN16_API    LocalAlloc(uint16_t flags, uint16_t bytes);
uint16_t __WIN16_API    LocalFree(uint16_t handle);
uint16_t __WIN16_API    LocalReAlloc(uint16_t handle, uint16_t bytes, uint16_t flags);
uint16_t __WIN16_API    LocalCompact(uint16_t min_free);
uint16_t __WIN16_API    LocalSize(uint16_t handle);
uint16_t __WIN16_API    GlobalAlloc(uint16_t flags, uint32_t bytes);
void __far *__WIN16_API GlobalLock(uint16_t handle);
int __WIN16_API         GetModuleFileName(uint16_t module, char __far *name, int size);

/* A DLL's local heap size and command line, from libentry.obj. */
extern uint16_t         __win16_heapsize;
extern char __far      *__win16_libcmdline;
int                     __win16_libstart(void);
/* Take the heap from Windows. */
void                    __win16_init_heap(void);
#if defined(__COMPACT__) || defined(__LARGE__)
int __win16_grow_heap(size_t incr);
#endif

/* A console window in the program (the QuickWin library of win16-sdk) sets
 * these to take the input and output of file descriptors 0, 1 and 2. They
 * are null otherwise, and those descriptors go to DOS. */
extern ssize_t (*__win16_console_read)(int fd, void *buf, size_t count);
extern ssize_t (*__win16_console_write)(int fd, const void *buf, size_t count);
#define __WIN16_CONSOLE_FD(fd) ((unsigned)(fd) <= 2)
#endif

#endif /* _LOCAL_MSDOS_H_ */
