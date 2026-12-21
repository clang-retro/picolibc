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

#ifndef _UNIX_SVR4_H_
#define _UNIX_SVR4_H_

/*
 * The System V Release 4 kernels: IRIX and Solaris. The svr4-*.c files
 * use these names for the system calls, the system call function and the
 * kernel structures that the two systems share.
 *
 * IRIX adds 1000 to the SVR4 numbers. Both use the SVR4 signal numbers,
 * error numbers, sigset_t (4 words), struct sigaction, siginfo_t layout
 * and termios flags.
 */

#include "local-unix.h"

#if defined(__sgi)
#include "../irix/local-irix.h"
typedef __irix_reg_t svr4_reg_t;
#define svr4_syscall6   __irix_syscall6
#define SVR4_IRIX       1
#define SVR4(irix, sol) (irix)
#elif defined(__sun)
#include "../solaris/local-solaris.h"
typedef long svr4_reg_t;
#define svr4_syscall6   __solaris_syscall6
#define SVR4_SOLARIS    1
#define SVR4(irix, sol) (sol)
#else
#error "svr4.h is for IRIX and Solaris"
#endif

#define R(x) ((svr4_reg_t)(intptr_t)(x))

/* System calls with up to six arguments and one result. */
#define svr4_call0(n)                   svr4_syscall6(n, 0, 0, 0, 0, 0, 0, NULL)
#define svr4_call1(n, a)                svr4_syscall6(n, R(a), 0, 0, 0, 0, 0, NULL)
#define svr4_call2(n, a, b)             svr4_syscall6(n, R(a), R(b), 0, 0, 0, 0, NULL)
#define svr4_call3(n, a, b, c)          svr4_syscall6(n, R(a), R(b), R(c), 0, 0, 0, NULL)
#define svr4_call4(n, a, b, c, d)       svr4_syscall6(n, R(a), R(b), R(c), R(d), 0, 0, NULL)
#define svr4_call5(n, a, b, c, d, e)    svr4_syscall6(n, R(a), R(b), R(c), R(d), R(e), 0, NULL)
#define svr4_call6(n, a, b, c, d, e, f) svr4_syscall6(n, R(a), R(b), R(c), R(d), R(e), R(f), NULL)

/* Solaris 11 (and illumos) do not have some old calls. */
#if SVR4_SOLARIS
#define svr4_at()    __solaris_use_at()
#define svr4_minor() __solaris_minor()
#else
#define svr4_at()    0
#define svr4_minor() 0
#endif

#define SVR4_AT_FDCWD            ((long)0xffd19553)
#define SVR4_AT_SYMLINK_NOFOLLOW 0x1000

/* The system call numbers. */
#define SYS_fork        SVR4(1002, 2)
#define SYS_link        SVR4(1009, 9)
#define SYS_linkat      7
#define SYS_chmod       SVR4(1015, 15)
#define SYS_chown       SVR4(1016, 16)
#define SYS_symlinkat   11
#define SYS_readlinkat  22
#define SYS_mount       SVR4(1021, 21)
#define SYS_umount      SVR4(1022, 22)
#define SYS_setuid      SVR4(1023, 23)
#define SYS_getuid      SVR4(1024, 24)
#define SYS_alarm       SVR4(1027, 27)
#define SYS_pause       SVR4(1029, 29)
#define SYS_utime       SVR4(1030, 30)
#define SYS_nice        SVR4(1034, 34)
#define SYS_sync        SVR4(1036, 36)
#define SYS_pgrpsys     SVR4(1039, 39)
#define SYS_dup         SVR4(1041, 41)
#define SYS_pipe        SVR4(1042, 42)
#define SYS_times       SVR4(1043, 43)
#define SYS_setgid      SVR4(1046, 46)
#define SYS_getgid      SVR4(1047, 47)
#define SYS_mknodat     48
#define SYS_msgsys      SVR4(1049, 49)
#define SYS_shmsys      SVR4(1052, 52)
#define SYS_semsys      SVR4(1053, 53)
#define SYS_ioctl       SVR4(1054, 54)
#define SYS_fchownat    56
#define SYS_fdsync      58
#define SYS_execve      SVR4(1059, 59)
#define SYS_umask       SVR4(1060, 60)
#define SYS_chroot      SVR4(1061, 61)
#define SYS_fcntl       SVR4(1062, 62)
#define SYS_ulimit      SVR4(1063, 63)
#define SYS_getdents    SVR4(1205, 81) /* IRIX: getdents64 */
#define SYS_getmsg      SVR4(1085, 85)
#define SYS_putmsg      SVR4(1086, 86)
#define SYS_poll        SVR4(1087, 87)
#define SYS_symlink     SVR4(1115, 89)
#define SYS_readlink    SVR4(1116, 90)
#define SYS_fchmod      SVR4(1153, 93)
#define SYS_fchown      SVR4(1152, 94)
#define SYS_sigprocmask SVR4(1164, 95)
#define SYS_sigsuspend  SVR4(1165, 96)
#define SYS_sigaltstack SVR4(1172, 97)
#define SYS_sigaction   SVR4(1162, 98)
#define SYS_sigpending  SVR4(1163, 99)
#define SYS_setcontext  SVR4(1169, 100)
#define SYS_fchmodat    101
#define SYS_statvfs     SVR4(1201, 103) /* IRIX: statvfs64 */
#define SYS_fstatvfs    SVR4(1202, 104) /* IRIX: fstatvfs64 */
#define SYS_waitid      SVR4(1170, 107)
#define SYS_utimesys    110
#define SYS_mmap        SVR4(1134, 115)
#define SYS_mprotect    SVR4(1136, 116)
#define SYS_munmap      SVR4(1135, 117)
#define SYS_fchdir      SVR4(1147, 120)
#define SYS_readv       SVR4(1181, 121)
#define SYS_writev      SVR4(1182, 122)
#define SYS_xmknod      SVR4(1161, 126)
#define SYS_setrlimit   SVR4(1076, 128) /* IRIX: setrlimit64 */
#define SYS_getrlimit   SVR4(1075, 129) /* IRIX: getrlimit64 */
#define SYS_lchown      SVR4(1178, 130)
#define SYS_getpmsg     SVR4(1176, 132)
#define SYS_putpmsg     SVR4(1177, 133)
#define SYS_getitimer   SVR4(1125, 157)
#define SYS_setitimer   SVR4(1126, 158)
#define SYS_setreuid    SVR4(1124, 202)
#define SYS_setregid    SVR4(1123, 203)
#define SYS_nanosleep   SVR4(1077, 199)
#define SYS_sigqueue    SVR4(1180, 190)

/* Solaris only. */
#define SYS_sol_memcntl       131
#define SYS_sol_uname         135
#define SYS_sol_setegid       136
#define SYS_sol_sysconfig     137
#define SYS_sol_sysinfo       139
#define SYS_sol_seteuid       141
#define SYS_sol_forksys       142
#define SYS_sol_setgroups     91
#define SYS_sol_getgroups     92
#define SYS_sol_pread         173
#define SYS_sol_pwrite        174
#define SYS_sol_rusagesys     181
#define SYS_sol_pollsys       183
#define SYS_sol_getcwd        229
#define SYS_sol_umount2       255
#define SYS_sol_clock_gettime 191
#define SYS_sol_clock_settime 192
#define SYS_sol_clock_getres  193

/* IRIX only. */
#define SYS_irix_syssgi      1040
#define SYS_irix_utssys      1057
#define SYS_irix_truncate    1112
#define SYS_irix_ftruncate   1113
#define SYS_irix_msync       1137
#define SYS_irix_getpgid     1143
#define SYS_irix_setpgid     1144
#define SYS_irix_fsync       1146
#define SYS_irix_sysinfo     1156
#define SYS_irix_pread       1187 /* pread64 */
#define SYS_irix_pwrite      1188 /* pwrite64 */
#define SYS_irix_fdatasync   1189
#define SYS_irix_sched_yield 1218

/* syssgi commands (IRIX). */
#define SGI_SETSID    20
#define SGI_SETGROUPS 40
#define SGI_GETGROUPS 41
#define SGI_RUSAGE    56
#define SGI_GETSID    65

/* sysinfo commands. */
#define SI_SYSNAME      1
#define SI_HOSTNAME     2
#define SI_RELEASE      3
#define SI_VERSION      4
#define SI_MACHINE      5
#define SI_HW_SERIAL    7
#define SI_SET_HOSTNAME 258

/* The SVR4 kernel sigset_t: 128 signals in four words. */
typedef struct {
    uint32_t bits[4];
} svr4_sigset_t;

/* Convert between picolibc's and the kernel's signal numbers and sets. */
int  __svr4_sig_to_kernel(int sig);
int  __svr4_sig_from_kernel(int ksig);
void __svr4_set_to_kernel(svr4_sigset_t *k, const sigset_t *s);
void __svr4_set_from_kernel(sigset_t *s, const svr4_sigset_t *k);

/* Kernel flags for open and fcntl F_GETFL/F_SETFL. */
long __svr4_oflags_to_kernel(int flags);
int  __svr4_oflags_from_kernel(long k);

/* The kernel clock_t: 32 bits on IRIX (all ABIs), a long on Solaris. */
#if SVR4_IRIX
typedef int32_t svr4_clock_t;
#else
typedef long svr4_clock_t;
#endif

/* The kernel timeval and timespec. IRIX keeps time_t at 32 bits in the
 * 64-bit ABI: its timeval has 32 bits of padding before the seconds, and
 * its timespec has them after the seconds. Clear a structure before the
 * kernel writes it, because the kernel does not write the padding. */
#if SVR4_IRIX && defined(__LP64__)
struct svr4_timeval {
    int  pad;
    int  sec;
    long usec;
};
struct svr4_timespec {
    int  sec;
    int  pad;
    long nsec;
};
#else
struct svr4_timeval {
    long sec, usec;
};
struct svr4_timespec {
    long sec, nsec;
};
#endif

/* The kernel siginfo_t. */
struct svr4_siginfo {
    int si_signo;
    int si_code;
    int si_errno;
    union {
        long __align;
        struct {
            int          pid;
            svr4_clock_t utime;
            int          status;
            svr4_clock_t stime;
        } chld;
        struct {
            int pid;
            int uid;
            union {
                int   i;
                void *p;
            } value;
        } kill;
        void *addr;
        int   pad[32];
    } u;
};

/* Fill picolibc's siginfo_t from the kernel's. */
void __svr4_siginfo_from_kernel(siginfo_t *si, const struct svr4_siginfo *k);

/* A wait status (the classic encoding) from a SIGCHLD siginfo. */
int  __svr4_wait_status(const struct svr4_siginfo *k);

/* The idtype_t values of waitid and the wait options. */
#define SVR4_P_PID         0
#define SVR4_P_PGID        2
#define SVR4_P_ALL         7

#define SVR4_WEXITED       0x01
#define SVR4_WTRAPPED      0x02
#define SVR4_WSTOPPED      0x04
#define SVR4_WCONTINUED    0x08
#define SVR4_WNOHANG       0x40
#define SVR4_WNOWAIT       0x80

#define SVR4_CLD_EXITED    1
#define SVR4_CLD_KILLED    2
#define SVR4_CLD_DUMPED    3
#define SVR4_CLD_TRAPPED   4
#define SVR4_CLD_STOPPED   5
#define SVR4_CLD_CONTINUED 6

#endif /* _UNIX_SVR4_H_ */
