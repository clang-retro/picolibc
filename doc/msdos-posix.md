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
| `unix-ucontext.c`, `unix-context.S` | `getcontext`, `setcontext`, `makecontext`, `swapcontext` (32-bit DOS) |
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
| `nanosleep.c` | `usleep` | 16-bit DOS: `nanosleep`. 32-bit DOS has its own `usleep`, which lets the other threads run. |

| `sigcore.c` | `sigaction`, `sigprocmask`, `sigpending`, `sigsuspend`, `kill`, `sigqueue`, `sigaltstack`, `pthread_sigmask` and `pthread_kill` (32-bit) | Refer to "Signals" below. |
| `itimer.c` | `setitimer`, `getitimer`, `alarm` | The timers count the ticks of the BIOS clock (about 55 ms). The three timers all count the real time. |
| `termios.c` | `tcgetattr`, `tcsetattr`, `tcdrain`, `tcflow`, `tcflush`, `tcsendbreak`, `tcgetsid` | Refer to "Terminal" below. |
| `posixcalls.c` | `pread`, `pwrite` | `lseek`, `read` or `write`, and `lseek` back to the old position. |
| `posixcalls.c` | `fsync`, `fdatasync`, `sync` | INT 21h function 68h (DOS 3.3 and later), or the close of a copy of the handle on older DOS. `sync` uses function 0Dh. |
| `posixcalls.c` | `lockf` | INT 21h function 5Ch. This function needs SHARE. Without SHARE, no other program can open the file at the same time, so the call succeeds. `F_LOCK` tries again each 55 ms. |
| `posixcalls.c` | `getrlimit`, `setrlimit`, `getrusage`, `getpriority`, `setpriority`, `ulimit` | `RLIMIT_NOFILE` is `FD_SETSIZE`. The other limits are `RLIM_INFINITY`. `getrusage` gives the time since the start as user time. The priority is always 0. |
| `posixcalls.c` | `ttyname`, `ttyname_r` | `CON` for a terminal. |
| `posixcalls.c` | `mknod` | Makes a regular file or a directory. |
| `posixcalls.c` | `clock_settime` | Sets the DOS clock (`CLOCK_REALTIME` only), to the second. |
| `posixcalls.c` | `brk`, `pthread_atfork` (32-bit) | `brk` moves the end of the heap with `sbrk`. `fork` always fails, so the `pthread_atfork` handlers never run. |
| `posixcalls.c` | `mkfifo`, `fchdir`, `chroot`, `vfork` | Fail with `ENOSYS`. |
| `posixcalls.c` | `isastream`, `getmsg`, `getpmsg`, `putmsg`, `putpmsg`, `fattach`, `fdetach` | DOS has no STREAMS. `isastream` gives 0. The message calls fail with `ENOSTR`, and `fattach` and `fdetach` with `ENOSYS`. |
| `ipc.c` | `ftok`, the System V calls (`msgget`, `semget`, `shmget` and the others), the POSIX semaphores and message queues | Refer to "IPC" below. |
| `mman.c` | `mmap`, `munmap`, `msync`, `mprotect`, `mlock`, `munlock`, `mlockall`, `munlockall`, `shm_open`, `shm_unlink` | Refer to "Memory maps" below. |
| `posixcalls.c` | `wait3`, `waitid` | Fail with `ECHILD`: there are no child processes. |
| `posixcalls.c` | `ptsname`, `unlockpt` | Fail with `EINVAL`: DOS has no pseudo-terminals. |

`ctermid` gives `CON`, the DOS console. `gets` is declared for
`_XOPEN_SOURCE` values less than 700, as in UNIX 98.

## Signals

DOS has one process. Thus all signals come from the program itself
(`kill`, `raise`, `sigqueue`, `abort`), from a timer (`setitimer`,
`alarm`, `ualarm`, `timer_settime`), or from Ctrl-C (SIGINT).

- A signal from the program is delivered before the call returns, if it
  is not blocked.
- A signal from a timer or from Ctrl-C is delivered at the next safe
  point: after the next DOS call of the program, or in `sigsuspend`,
  `pause`, `sigtimedwait` and the sleep calls. Each DOS call goes through
  `__msdos_int21`, which does the check. The check costs one byte test
  when no signal waits.
- A program that runs in a loop with no DOS call does not get timer or
  Ctrl-C signals until the loop makes a DOS call.
- `nanosleep`, `usleep` and `sleep` stop with `EINTR` after a handler
  runs. `nanosleep` gives the time that is left.
- Ctrl-C: when SIGINT has a handler or is ignored, the library sets the
  INT 23h handler. On 32-bit DOS, the DPMI host gives INT 23h to a
  protected-mode handler (`dpmi/sigint.S`). The handler marks SIGINT, and
  DOS continues its call. With `SIG_DFL`, DOS ends the program, as before.
- The default action of SIGCHLD, SIGURG, SIGWINCH, SIGCONT and the stop
  signals is to ignore the signal. The default action of the other
  signals ends the program with the exit code 128 plus the signal number.
- SIGKILL and SIGSTOP cannot be caught, blocked or ignored.
- `sigaltstack` keeps the stack, but the handlers run on the stack of the
  program.
- Processor exceptions (for example a division by zero) do not make
  signals.

## IPC

DOS runs one process, so all IPC objects are in the memory of the
program. They connect the threads of the program (32-bit DOS) and the
signal handlers with the main program.

- System V: each kind (message queues, semaphore sets, shared memory)
  has 32 entries. `ftok` makes the key from a hash of the full path,
  because DOS files have no inode numbers.
- A call that must wait (`msgrcv`, `semop`, `sem_wait`, `mq_receive` and
  the others) gives the time to the other threads, and delivers the
  signals. It stops with `EINTR` after a signal handler runs.
- `GETNCNT` and `GETZCNT` give 0.
- POSIX semaphores and message queues have names of up to `NAME_MAX`
  bytes. A named object goes away after the unlink call and the last
  close. `mq_notify` sends the signal with `sigqueue`.

## Memory maps

DOS has no paging. A map is a block of memory from `malloc`:

- `MAP_ANONYMOUS` gives zeroed memory.
- A map of a file gets the bytes of the file. With `MAP_SHARED` and
  `PROT_WRITE`, `msync` and `munmap` write the block back to the file.
- Two `MAP_SHARED` maps of one `shm_open` object at the same offset give
  the same block. Other maps of one file are separate copies.
- `shm_open` makes the file `SHMxxxxx.TMP` (a hash of the name) in the
  directory of `TMP` or `TEMP`, or in the current directory.
- `MAP_FIXED` is accepted only inside a map that is already there.
- `mprotect` keeps the protection but cannot enforce it. On 32-bit DOS,
  `mlock` and `munlock` lock the memory with DPMI. The other lock calls
  succeed.

## Terminal

The terminal is the DOS console (CON). `tcgetattr` and `tcsetattr` work
on a descriptor that is a device, and fail with `ENOTTY` for a file.

- With `ICANON` (the default), `read` gets a line from DOS, with the
  line editing of DOS.
- Without `ICANON`, `read` on the console takes the keys one at a time
  (INT 21h function 07h, or 08h with `ISIG`). It obeys `ECHO`, `ICRNL`,
  `INLCR`, `VMIN` and `VTIME`. With `ISIG`, Ctrl-C makes SIGINT.
- `tcflush` with `TCIFLUSH` discards the keys that wait (function 0Ch).
- The other flags are kept, but they have no effect.

## Limits

- `<varargs.h>`: a function of the form `f(va_alist) va_dcl` must have
  no named parameters, and it compiles only as C23 or C++. Clang has its
  own `<varargs.h>` that comes first in the search path. That header
  stops the build, thus clang must use the `<varargs.h>` of the sysroot.
- `syslog` adds each message to the file that the `SYSLOG` environment
  variable names. With no `SYSLOG`, the messages are lost. With
  `LOG_PERROR`, `syslog` also writes to the standard error.
- The `utmpx` database is empty. `catgets` always gives the default
  message.
- `dlopen` always fails, because DOS programs are static.
- `regexp` is the name of the `<regexp.h>` page in UNIX 98, not a
  function. Thus the measurement reports it as missing.
