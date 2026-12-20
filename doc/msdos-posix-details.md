# The UNIX 98 calls on DOS: details

This file gives the details of the DOS layer of picolibc for signals, IPC,
memory maps, the terminal and threads. The overview is in
[msdos-posix.md](msdos-posix.md).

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
program. They connect the threads of the program and the signal handlers
with the main program.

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

## Threads

DOS has no threads, so `thread.c` switches the threads itself. The same
code serves 16-bit DOS (all memory models, `switch.S`) and 32-bit DOS
(`dpmi/switch.S`).

- The threads are cooperative. A thread runs until it calls a function
  that waits: `pthread_join`, `pthread_mutex_lock` on a locked mutex,
  `pthread_cond_wait`, the read-write locks, `sched_yield`, the sleep
  calls, or an IPC call that waits. Then the next thread runs. A thread
  that does not wait stops all other threads.
- Each thread has a stack from `malloc`: 8 KiB on 16-bit DOS, 64 KiB on
  32-bit DOS. `pthread_attr_setstacksize` and `pthread_attr_setstack`
  change it. The smallest stack is `PTHREAD_STACK_MIN`. On 16-bit DOS
  with far data, the stack has its own segment (SS), and a stack is at
  most 64 KiB.
- The huge model needs the clang of `clang-retro/llvm` that gives SS for
  the address of a local variable. An older clang gives DS, which is
  correct only for the main thread.
- `pthread_attr_setstackaddr` takes the top of the stack, as on most
  systems, because the stack grows down.
- All threads have the same priority, and they run in turn. The
  scheduling policy and priority (`pthread_attr_setschedpolicy`,
  `pthread_setschedparam`, `sched_setscheduler` and the others), the
  contention scope, the guard size, the concurrency level and the mutex
  priority ceilings are kept and given back, but they have no effect.
  `SCHED_FIFO` and `SCHED_RR` have the priorities 1 to 32, `SCHED_OTHER`
  has 0. `sched_rr_get_interval` gives one tick of the BIOS clock.
- `PTHREAD_PROCESS_SHARED` works the same as `PTHREAD_PROCESS_PRIVATE`,
  because DOS runs one process.
- Cancellation: `pthread_cancel` marks the thread. The thread stops at
  its next cancellation point: `pthread_join`, `pthread_cond_wait`,
  `pthread_cond_timedwait`, `pthread_testcancel`, the sleep calls and the
  IPC calls that wait. With `PTHREAD_CANCEL_ASYNCHRONOUS`, the thread
  stops at its next thread switch. A cancelled thread runs its cleanup
  handlers (`pthread_cleanup_push`) and its key destructors, and
  `pthread_join` gives `PTHREAD_CANCELED`.
- The read-write locks give the priority to the readers: a thread can
  get a read lock again while it has one, also when a writer waits.
- `pthread_atfork` succeeds, but `fork` always fails, so the handlers
  never run.
- `errno` is one variable for all threads. The calls that wait keep its
  value across a thread switch.
