# The UNIX layer (libos/unix)

The UNIX layer adds the UNIX 98 system interfaces to the picolibc
sysroots for classic UNIX systems. At this time, the IRIX, Solaris,
FreeBSD, NetBSD and OpenBSD layers use it. The DOS layer uses some of
the generic files (refer to [msdos-posix.md](msdos-posix.md)).

## Files

The layer has three groups of files in `libos/unix`. The BSD system
calls are in `libos/bsd`.

| Files | Contents |
|---|---|
| `svr4.h`, `svr4-*.c` | The System V Release 4 system calls. IRIX and Solaris use the same SVR4 kernel interface. |
| `unix-*.c` | Generic code. This code uses only POSIX calls and the hooks below. |
| `include/` | Headers that the C library does not have: `pthread.h`, `semaphore.h`, `ucontext.h`, `aio.h`, `mqueue.h`, `ftw.h`, `syslog.h`, `sys/ipc.h` and other headers. |

The generic files have the prefix `unix-`. This prevents a name
conflict with the files of the C library in the same static library.

### The SVR4 files

| File | Contents |
|---|---|
| `svr4.h` | The system call numbers. IRIX adds 1000 to the SVR4 numbers. The macro `SVR4(irix, sol)` selects the number. |
| `svr4-sig.c` | `sigaction`, `sigprocmask` and the other signal calls. The translation of signal numbers, signal sets and `siginfo_t`. |
| `svr4-proc.c` | `fork`, `execve`, `waitpid`, `waitid`, `pipe`, `dup`, user and group IDs, `uname`, `times`, resource limits. |
| `svr4-file.c` | `fcntl`, `poll`, `readv`, `writev`, `pread`, `pwrite`, `truncate`, `statvfs`, `mknod`, the directory read hooks. |
| `svr4-tty.c` | `termios.h` and the terminal control calls. |
| `svr4-mem.c` | `mmap`, `munmap`, `mprotect`, `msync`, `mlock`. The thread stack hooks. |
| `svr4-time.c` | `alarm`, `getitimer`, `setitimer`, the sleep hook. |
| `svr4-ipc.c` | System V message queues, semaphores and shared memory. |
| `svr4-stream.c` | `getmsg`, `putmsg`, `getpmsg`, `putpmsg`, `isastream`. |

The kernel structures (for example `struct termios`, `struct flock`
and `struct msqid_ds`) are different from the structures of
picolibc. The SVR4 files change each structure between the two
layouts.

On Solaris 11 and illumos, some old calls (for example `open` and
`chmod`) are not available. `svr4_at()` gives 1 on these systems. Then
the code uses the `*at` calls.

### The BSD files

The files `libos/bsd/bsd-*.c` have the same calls as the SVR4 files,
for FreeBSD, NetBSD and OpenBSD.

| File | Contents |
|---|---|
| `bsd-unix.h`, `bsd-unix.c` | The call macros, the release tests, the kernel time and signal set layouts, `sysctl`, the change of open flags. |
| `bsd-sig.c` | `sigaction`, `sigprocmask`, `sigpending`, `sigsuspend`, `sigaltstack`, `sigqueue`. |
| `bsd-proc.c` | `fork`, `execve`, `waitpid`, `wait3`, `waitid`, `pipe`, `dup`, user and group IDs, resource limits, `uname`, `gethostname`. |
| `bsd-file.c` | `fcntl`, `dup2`, `chmod`, `chown`, `link`, `mknod`, `pread`, `pwrite`, `truncate`, `readv`, `poll`, `utimes`, `statvfs`, the directory read hooks, `__unix_getcwd`. |
| `bsd-tty.c` | `termios.h` through `TIOCGETA` and `TIOCSETA`, `ptsname`, `unlockpt`. |
| `bsd-mem.c` | `mmap`, `munmap`, `mprotect`, `msync`, `mlock`. The thread stack hooks. |
| `bsd-time.c` | `alarm`, `getitimer`, `setitimer`, the sleep hook. |
| `bsd-ipc.c` | System V message queues, semaphores and shared memory. |

A BSD kernel sends `SIGSYS` for a call that it does not have. Thus the
code does not try a call to find out if the kernel has it. The code
selects each call number and each kernel structure from the release
of the kernel:

- FreeBSD: `kern.osreldate` in `__fbsd_rel`. The macro is `FB(rel)`.
- NetBSD: `kern.osrevision` in `__nbsd_rev`. The macro is
  `NB(major, minor)`. The start code reads the value.
- OpenBSD: `kern.osrevision` in `__obsd_rev`, and `__obsd_era`. The
  macro is `OB(yyyymm)`.

Some calls have a 64-bit argument. On a 32-bit CPU this argument uses
two words. Thus `__bsd_syscall8` takes eight argument words.
`struct bsd_args` and `bsd_arg64` put the words in the correct order
and alignment.

Signal handlers:

- FreeBSD and OpenBSD: the kernel supplies the return code. The handler
  returns.
- NetBSD 2.0 and later: the layer uses `__sigaction_sigtramp` (340)
  with version 2. The handler wrapper calls `setcontext` with the
  context from the kernel when the handler returns.
- NetBSD before 2.0: the layer uses the old `__sigaction14` (291).

OpenBSD 6.4 and later stops a program when the stack of a thread is not
`MAP_STACK` memory. Thus the thread stacks come from `mmap` with
`MAP_STACK`. OpenBSD 7.5 and later also needs the address of the trap
for each call number. `bsd-asm-pinsyscalls.h` lists all the numbers.

### The generic files

| File | Contents |
|---|---|
| `unix-pthread.c` | User-mode threads, mutexes, condition variables, read-write locks, keys, cancellation, `pthread_atfork`, `sched.h`, and `__cxa_thread_atexit_impl` for the destructors of C++ `thread_local` objects. |
| `unix-sem.c` | `semaphore.h`. Named semaphores use files. `__unix_ipc_path` makes the file names for named semaphores, `shm_open` and `mqueue.h`. |
| `unix-ucontext.c`, `unix-context.S`, `context.h` | `getcontext`, `setcontext`, `makecontext`, `swapcontext`. The thread switch uses these. |
| `unix-context-xcoff.c` | The context switch for AIX on PowerPC. The XCOFF assembler cannot read `unix-context.S`, thus this file has the same code as naked C functions in one csect. The layout of the saved registers is the same as in `unix-context.S`. |
| `unix-signal.c` | `signal`, `raise`, `killpg`, the System V signal calls, `sigwait` and the related calls. |
| `unix-time.c` | `clock_gettime` and `ftime`. |
| `unix-nanosleep.c` | `nanosleep` and `usleep`, over the `__unix_nanosleep` hook. The SCO and AIX layers also use this file. |
| `unix-timer.c` | `ualarm`, `timer_create` and the related calls, over `setitimer`. The DOS layer also uses this file. |
| `unix-dirent.c`, `unix-dirent.h` | `opendir`, `readdir`, `seekdir`, `telldir` and the related calls. The SCO and AIX PS/2 layers also use these files. |
| `unix-getcwd.c` | `getcwd` and `getwd`. |
| `unix-getentropy.c` | `getentropy`, from `/dev/urandom` or `/dev/random`. `arc4random` gets its seed here. |
| `unix-emutls.c` | `__emutls_get_address`: thread-local variables for clang's emulated TLS, a copy for each thread. The DOS, SCO and AIX layers also use this file (one copy for the one thread when there are no threads). |
| `unix-atomic.c` | The `__atomic_*` calls for the operations that the CPU cannot do in one instruction (64-bit values on a 386 or i486, all sizes on SPARC V8). The threads are cooperative, thus plain operations are atomic. The DOS, SCO and AIX layers also use this file. |
| `unix-termios.c` | The `cfget*speed` and `cfset*speed` calls. |
| `unix-ipc.c` | `ftok`, `shm_open`, `mqueue.h`. |
| `unix-aio.c` | `aio.h`. The DOS layer also uses this file. |
| `unix-misc.c` | `fork` with the `pthread_atfork` handlers, `select`, `lockf`, `ttyname` and other calls. |
| `unix-realpath.c` | `realpath`. It follows symbolic links with `readlink`. The SCO, AIX and Linux layers also use this file. |
| `sysv386.c`, `sysv386.h` | The System V calls that SCO and AIX PS/2 share: `link`, `chmod`, `utimes`, `fcntl`, `pause`, `getdents`, `statfs` and the `__unix_nanosleep` hook (with `poll`, or with `nap` on OpenServer). |
| `unix-xsi.c` | `tempnam`, `getw`, `putw`, `insque`, `remque`, `confstr`, `initstate`, `setstate`, `ctermid`, `cuserid` and the `dlopen` stubs. These calls use no system call of their own. The DOS layer also uses this file. |
| `unix-ftw.c`, `unix-glob.c`, `unix-wordexp.c` | `ftw`, `nftw`, `glob`, `wordexp`. |
| `unix-regex.c` | `regexp.h`, `re_comp.h`, `regcmp` and `regex`. |
| `unix-syslog.c` | `syslog.h`. |
| `unix-crypt.c` | `crypt`, `setkey`, `encrypt` (DES). |
| `unix-nls.c` | `nl_types.h`, `fmtmsg`, `utmpx.h`. |

## Hooks

Each OS layer supplies these functions to the generic code:

| Hook | Use |
|---|---|
| `__unix_fork` | Make a child process. |
| `__unix_nanosleep` | Stop the process for a time. |
| `__unix_stack_alloc`, `__unix_stack_free` | Get and release the stack of a thread. |
| `__unix_tls_new`, `__unix_tls_size` | Only on a CPU whose context has the thread pointer (`CTX_TP` in `context.h`): make the TLS block of a new thread. |
| `__unix_getdents` | Read directory records from a file descriptor. |
| `__unix_dirent` | Change one directory record into a `struct dirent`. Return the length of the record. |
| `__unix_getcwd` | Optional (weak). Get the current directory from the kernel. If it is not available, `getcwd` reads the parent directories. |

## The Linux layer on IA-64

The Linux layer (`libos/linux`) uses `unix-pthread.c`, `unix-ucontext.c`
and `unix-context.S` on IA-64. `libos/linux/unix-threads.c` supplies the
hooks. All threads run on one kernel thread, as on the other layers.

- The context has the register stack: `__unix_ctx_save` does `flushrs`
  and keeps `ar.bsp`, `ar.rnat` and `ar.pfs`. `__unix_ctx_load` does
  `loadrs`, sets `ar.bspstore` and `ar.rnat` and returns with `br.ret`.
- `makecontext` puts the register stack at the bottom of the stack area
  and the memory stack at the top.
- The context has the thread pointer (`r13`). Each thread gets its own
  TLS block, with the layout that the start code makes for the main
  thread. Thus `thread_local` variables use the native TLS of the
  compiler.
- `nanosleep` lets the other threads run. `pause` uses `sigsuspend`,
  because IA-64 has no `pause` system call.

## Threads

The threads are in user mode. All threads use one kernel thread. A
thread switch occurs only when a thread waits (for example in
`pthread_mutex_lock`, `pthread_cond_wait`, `sem_wait`, `nanosleep` or
`sched_yield`). A thread that waits in a system call (for example
`read`) stops all threads.

Each thread has its own stack from `__unix_stack_alloc`. The stack
comes from `mmap`. If `mmap` fails, the stack comes
from `malloc`.

SCO, AIX and AIX PS/2 use only the threads, `ucontext.h` and the
related files of this layer. `sys/features.h` sets
`__PICOLIBC_UNIX_THREADS` for these systems. Their stacks come from
`malloc` (`libos/fallback/pt-stack.c`). On AIX on PowerPC, the kernel
call to sleep is not known, thus `__unix_nanosleep` reads
`CLOCK_MONOTONIC` in a loop.

## Limits

- `mqueue.h` uses files in `/tmp`. Named semaphores and `shm_open`
  also use files in `/tmp`.
- The `aio.h` calls do the operation immediately.
- `timer_create` gives one timer. It uses `ITIMER_REAL`.
- `dlopen` always fails, because the programs are static.
- `syslog` writes to `/dev/console`. With `LOG_PERROR`, it also writes
  to the standard error.
- The `utmpx` database is empty. `catgets` always gives the default
  message.
- `fattach` and `fdetach` return `ENOSYS`.
- On IRIX, `mlock`, `mlockall` and the related calls return `ENOSYS`.
- `getpriority` and `setpriority` operate on the current process only
  on IRIX and Solaris.
- On the BSDs, `getmsg`, `putmsg` and the other STREAMS calls return
  `ENOSYS`. `isastream` gives 0 for an open file.
- On the BSDs, `waitid` uses `wait4`. `WNOWAIT` gives `EINVAL`.
- `statvfs` and `fstatvfs` return `ENOSYS` on FreeBSD before 5.0,
  NetBSD before 3.0 and OpenBSD before 5.5.
- On old releases that do not have the new IPC structures, `IPC_STAT`
  and `IPC_SET` return `ENOSYS`. `IPC_RMID` operates.

## Tests

The unix-sdk repository has the test program `examples/posixtest.c`.
The IRIX and Solaris test scripts of unix-sdk run it in qemu-irix,
qemu-solaris and qemu-solarisx86. The BSD test scripts of unix-sdk run
it on the real kernels in QEMU: FreeBSD 14.4 and NetBSD 10.1 (x86-64),
and the OpenBSD 3.4, 5.5 and 8.0 installer kernels (32-bit x86).
