# The UNIX 98 calls on DOS

This file tells how the DOS layer of picolibc (`libos/msdos`) supplies the
UNIX 98 (XSI) calls. The calls are the same for 16-bit DOS
(`i8086-pc-msdos`, all memory models) and 32-bit DOS (`i386-pc-msdos`).

## Measurement

The `tools/completeness/measure.py` script of `clang-retro/unix-sdk`
compiles and links one small program for each UNIX 98 interface. Use it
with the DOS compiler and the DOS sysroot:

```sh
python3 -I tools/completeness/measure.py --missing \
  --cc "clang --target=i386-pc-msdos --sysroot=SYSROOT -lsocket"
```

The network calls (`<sys/socket.h>`, `<netdb.h>` and the others) are in
`libsocket.a` of `clang-retro/dos-sdk`. Thus add `-lsocket`.

The result is 709 of 710 interfaces and 72 of 72 headers, for 16-bit DOS
(large model) and for 32-bit DOS. The interface that is missing is
`regexp` (refer to "Limits" below).

The details of signals, IPC, memory maps, the terminal and threads are
in [msdos-posix-details.md](msdos-posix-details.md).

## Calls from the UNIX layer

The DOS layer compiles these generic files of `libos/unix` (refer to
[unix-layer.md](unix-layer.md)). These files use only POSIX calls.

| File | Calls |
|---|---|
| `unix-ftw.c` | `ftw`, `nftw` |
| `unix-glob.c` | `glob`, `globfree` |
| `unix-wordexp.c` | `wordexp`, `wordfree` |
| `unix-syslog.c` | `openlog`, `syslog`, `setlogmask`, `closelog` |
| `unix-regex.c` | `<regexp.h>`, `re_comp`, `re_exec`, `regcmp`, `regex` |
| `unix-crypt.c` | `crypt`, `setkey`, `encrypt` |
| `unix-nls.c` | `catopen`, `catgets`, `catclose`, `fmtmsg`, the `utmpx` calls |
| `unix-signal.c` | `signal`, `bsd_signal`, `raise`, `killpg`, `sighold`, `sigrelse`, `sigignore`, `sigpause`, `sigset`, `siginterrupt`, `sigstack`, `pause`, `sigtimedwait`, `sigwaitinfo`, `sigwait` |
| `unix-timer.c` | `ualarm`, `timer_create`, `timer_delete`, `timer_settime`, `timer_gettime`, `timer_getoverrun` |
| `unix-termios.c` | `cfgetispeed`, `cfgetospeed`, `cfsetispeed`, `cfsetospeed` |
| `unix-aio.c` | `aio_read`, `aio_write`, `aio_error`, `aio_return`, `aio_cancel`, `aio_fsync`, `aio_suspend`, `lio_listio`: each operation is complete when the call returns |
| `unix-ucontext.c`, `unix-context.S` | `getcontext`, `setcontext`, `makecontext`, `swapcontext`. On 16-bit DOS, a stack from `makecontext` keeps the segment of `uc_stack.ss_sp`. |
| `unix-xsi.c` | `tempnam`, `getw`, `putw`, `insque`, `remque`, `wcswcs`, `confstr`, `initstate`, `setstate`, `ctermid`, `cuserid`, `ttyslot`, `grantpt`, the `dlopen` stubs |

The DOS layer installs the headers of these calls: `<ftw.h>`,
`<syslog.h>`, `<regexp.h>`, `<re_comp.h>`, `<nl_types.h>`, `<fmtmsg.h>`,
`<utmpx.h>`, `<ulimit.h>`, `<varargs.h>`, `<dlfcn.h>`, `<aio.h>`,
`<mqueue.h>`, `<semaphore.h>`, `<stropts.h>`, `<ucontext.h>`, `<sys/ipc.h>`,
`<sys/msg.h>`, `<sys/sem.h>`, `<sys/shm.h>` and `<sys/utsname.h>`.

## Calls of the DOS layer

| File | Calls | Behavior on DOS |
|---|---|---|
| `uname.c` | `uname` | `sysname` is the DOS system (from the OEM number of INT 21h function 30h): `MS-DOS`, `PC DOS`, `DR-DOS`, `Novell DOS` or `FreeDOS`. `release` is the true DOS version (function 3306h on DOS 5 and later). `nodename` is the `HOSTNAME` environment variable, or `localhost`. `machine` is `i8086` or `i386`. |
| `ids.c` | `geteuid`, `getgid`, `getegid`, `setuid`, `setgid`, `setreuid`, `setregid`, `getgroups` | DOS has one user, root (ID 0). The calls that set an ID succeed and do nothing. `getgroups` gives one group, 0. |
| `ids.c` | `getppid` | The PSP segment of the parent program (offset 16h of the PSP). |
| `ids.c` | `getpgrp`, `getpgid`, `setpgid`, `setpgrp`, `getsid`, `setsid`, `tcgetpgrp`, `tcsetpgrp` | The program is the leader of its process group and of its session. `setsid` fails with `EPERM`, as POSIX tells for a group leader. |
| `ids.c` | `chown`, `fchown`, `lchown` | DOS files have no owner. The calls make sure that the file is there, and do nothing. |
| `ids.c` | `gethostid`, `nice`, `getdtablesize` | `gethostid` gives 0x7f000001. `nice` has no effect and gives 0. `getdtablesize` gives `FD_SETSIZE` (256). |
| `dirent.c` | `telldir`, `seekdir` | `telldir` gives the number of entries read. DOS cannot go back in a search, so `seekdir` starts the search again and skips entries. |
| `getcwd.c` | `getwd` | `getcwd` with `PATH_MAX` bytes. |
| `ftime.c` | `ftime` | The DOS clock, to 10 ms. 32-bit DOS also has it now. |
| `nanosleep.c` | `nanosleep`, `usleep` | While a call sleeps, the other threads run. With no other thread, the call gives its time to the multitasker (INT 2Fh, AX=1680h). |

| `sigcore.c` | `sigaction`, `sigprocmask`, `sigpending`, `sigsuspend`, `kill`, `sigqueue`, `sigaltstack`, `pthread_sigmask` and `pthread_kill` | Refer to [Signals](msdos-posix-details.md#signals). |
| `itimer.c` | `setitimer`, `getitimer`, `alarm` | The timers count the ticks of the BIOS clock (about 55 ms). The three timers all count the real time. |
| `termios.c` | `tcgetattr`, `tcsetattr`, `tcdrain`, `tcflow`, `tcflush`, `tcsendbreak`, `tcgetsid` | Refer to [Terminal](msdos-posix-details.md#terminal). |
| `posixcalls.c` | `pread`, `pwrite` | `lseek`, `read` or `write`, and `lseek` back to the old position. |
| `posixcalls.c` | `fsync`, `fdatasync`, `sync` | INT 21h function 68h (DOS 3.3 and later), or the close of a copy of the handle on older DOS. `sync` uses function 0Dh. |
| `posixcalls.c` | `lockf` | INT 21h function 5Ch. This function needs SHARE. Without SHARE, no other program can open the file at the same time, so the call succeeds. `F_LOCK` tries again each 55 ms. |
| `posixcalls.c` | `getrlimit`, `setrlimit`, `getrusage`, `getpriority`, `setpriority`, `ulimit` | `RLIMIT_NOFILE` is `FD_SETSIZE`. The other limits are `RLIM_INFINITY`. `getrusage` gives the time since the start as user time. The priority is always 0. |
| `posixcalls.c` | `ttyname`, `ttyname_r` | `CON` for a terminal. |
| `posixcalls.c` | `mknod` | Makes a regular file or a directory. |
| `posixcalls.c` | `clock_settime` | Sets the DOS clock (`CLOCK_REALTIME` only), to the second. |
| `posixcalls.c` | `brk` (32-bit) | `brk` moves the end of the heap with `sbrk`. |
| `thread.c` | All the `pthread_` calls of UNIX 98, `sched_yield` and the other `sched_` calls | Refer to [Threads](msdos-posix-details.md#threads). |
| `posixcalls.c` | `mkfifo`, `fchdir`, `chroot`, `vfork` | Fail with `ENOSYS`. |
| `posixcalls.c` | `isastream`, `getmsg`, `getpmsg`, `putmsg`, `putpmsg`, `fattach`, `fdetach` | DOS has no STREAMS. `isastream` gives 0. The message calls fail with `ENOSTR`, and `fattach` and `fdetach` with `ENOSYS`. |
| `ipc.c` | `ftok`, the System V calls (`msgget`, `semget`, `shmget` and the others), the POSIX semaphores and message queues | Refer to [IPC](msdos-posix-details.md#ipc). |
| `mman.c` | `mmap`, `munmap`, `msync`, `mprotect`, `mlock`, `munlock`, `mlockall`, `munlockall`, `shm_open`, `shm_unlink` | Refer to [Memory maps](msdos-posix-details.md#memory-maps). |
| `posixcalls.c` | `wait3`, `waitid` | Fail with `ECHILD`: there are no child processes. |
| `posixcalls.c` | `ptsname`, `unlockpt` | Fail with `EINVAL`: DOS has no pseudo-terminals. |

`ctermid` gives `CON`, the DOS console. `gets` is declared for
`_XOPEN_SOURCE` values less than 700, as in UNIX 98.

## Limits

- `<varargs.h>`: as C23 or C++, a function of the form
  `f(va_alist) va_dcl` must have no named parameters. Before C23, the
  arguments start at the address of `va_alist`, as in the old UNIX
  compilers, and named parameters before `va_alist` are possible. Call
  such a function from another source file: in the file with the
  definition, clang gives the call only the named parameters. The
  `<varargs.h>` of clang must pass the build to the `<varargs.h>` of the
  sysroot (`#include_next`); the clang of `clang-retro/llvm` does this.
- `syslog` adds each message to the file that the `SYSLOG` environment
  variable names. With no `SYSLOG`, the messages are lost. With
  `LOG_PERROR`, `syslog` also writes to the standard error.
- The `utmpx` database is empty. `catgets` always gives the default
  message.
- `dlopen` always fails, because DOS programs are static.
- `regexp` is the name of the `<regexp.h>` page in UNIX 98, not a
  function. Thus the measurement reports it as missing.
