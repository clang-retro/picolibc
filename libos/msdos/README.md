# picolibc on DOS

This directory has DOS support for picolibc on the i8086 target of the
[clang-retro LLVM toolchain](https://github.com/clang-retro/llvm). It is built
into `libc.a` itself, together with `crt0.obj`, so a program needs
nothing else from picolibc.

## Building

One build per memory model (`tiny` makes .COM programs, `small` makes
.EXE programs), with clang, `llvm-ar` and `omf-ld` (the LLVM linker for
DOS) on `PATH`:

```sh
meson setup build-small \
    --cross-file scripts/cross-clang-i8086-msdos-small.txt \
    -Dos-msdos=true -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=true -Dsingle-thread=true \
    -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-small
ninja -C build-small install
```

Copy `include/` to `<sysroot>/include` and `lib/crt0.obj` and `lib/libc.a`
to `<sysroot>/lib/small`. `clang --target=i8086-pc-msdos --sysroot=<sysroot>`
then links them, with `libclang_rt.builtins.a`, by default.

## What the startup code does

`crt0.S` sets DS, ES and SS to DGROUP (an .EXE starts with SS at its
STACK segment), clears BSS (and with far data pointers the far BSS after
the stack) and calls `__msdos_start` in `start.c`, which:

- sets up the heap. In a small or medium model .EXE it is the rest of
  DGROUP after the stack, up to 64 KiB or the end of the program's memory.
  In compact and large it is a segment of its own after the program (after
  far BSS), up to 64 KiB; in huge it runs from there to the end of the
  program's memory. In a .COM it ends 2 KiB below the stack, which DOS
  puts at the top of the segment.
- splits the command tail at PSP:80h into `argv`. Double quotes group
  words, and `\"` is a quote, as in the Microsoft C runtime.
- copies the environment block into `environ` and takes `argv[0]` from
  the program path after it (DOS 3 and later).
- runs the constructors (the XI segment) and calls `exit(main(...))`.
  `exit` runs `atexit` handlers and destructors (the YI segment).

The stack of an .EXE is 4 KiB; build with
`-D__MSDOS_STACK_SIZE=<bytes>` in `c_args` to change it, or link a
program with the linker's `option stack=<bytes>`, which makes the STACK
segment larger. In the small and medium models crt0 records the top of the
stack in `__msdos_stack_top`, and the heap starts there when that is after
`__heap_start`.

In every model but tiny, DGROUP starts with 16 bytes that nothing uses
(in Windows, the bytes that Windows keeps), so that no variable or string
is at offset 0, where a near pointer to it would be null.

## System calls

File I/O, `stat`, directories, `rename`, `dup`/`dup2`, `isatty`, the clock
(`time`, `gettimeofday`, `clock_gettime`, `times`, `nanosleep`) and `_exit`
use INT 21h. DOS error codes become `errno` values in `error.c`.

- Handles are in text or binary mode, as with DOS C compilers. In text
  mode, writes turn LF into CR LF, and reads turn CR LF into LF and stop
  at Ctrl-Z (a CR with no LF after it is kept). Binary mode reads and
  writes bytes as they are.
  - `fopen` opens a file in binary mode with `b` in the mode (`"rb"`,
    `"w+b"`), and in text mode otherwise (`t`, as in `"wt"`, also asks
    for text).
  - `open` takes `O_TEXT` or `O_BINARY`; with neither, it uses `_fmode`,
    which starts as `O_TEXT`.
  - `setmode(fd, O_TEXT or O_BINARY)` (also `_setmode`, declared in
    `<io.h>` and `<fcntl.h>`) changes a handle's mode and returns the old
    one.
  - The standard handles 0 to 4 start in text mode.
  - `ftell` and `fseek` on a text stream use file offsets, so `ftell`
    counts each line end as 2 bytes. It assumes each LF still in the
    stdio buffer came from a CR LF.
  - After a read stops at Ctrl-Z, the file stays at the Ctrl-Z and
    further reads return 0 until the program seeks.
- Creating a file with `O_TRUNC` (`fopen(..., "w")`) also writes 0 bytes
  at its start, which truncates it on emulators (emu2) that don't empty
  an existing file on INT 21h function 3Ch.
- `O_APPEND` seeks to the end before each write.
- `opendir`, `readdir`, `rewinddir` and `closedir` use find first and
  find next (INT 21h functions 4Eh and 4Fh), with hidden and system
  entries; `dirfd` and `fdopendir` fail. `stat` also finds directories
  named with a trailing `\`, `.` or `..` and the root of a drive, through
  the canonical name (function 60h), which is also `realpath`. `lstat`
  is `stat`. `remove` deletes a file, or an empty directory with
  `rmdir`.
- `chmod` sets or clears the read-only attribute from the owner write
  bit (function 43h); `fchmod` fails with `ENOSYS`. `truncate` and
  `ftruncate` write 0 bytes at the new size. `utime`, `utimes`,
  `utimensat` and `futimens` set a file's date and time (function 5701h),
  to 2 seconds. `statvfs` and `fstatvfs` report the drive's clusters
  (function 36h). `link` and `symlink` fail with `ENOSYS`, and `readlink`
  with `EINVAL`.
- The DOS clock is local time; it is treated as UTC. It ticks about 18
  times a second.
- In 16-bit DOS programs, `fork`, `waitpid` and `_exit` use the process
  kernel of dos-sdk (`KERNEL.COM`, `kernel.c`) when it is resident.
  Then `getpid` and `getppid` give the IDs of the kernel, and
  `sched_yield`, `sleep` and the thread waits give the processor to the
  other processes. `pipe` makes a pipe from two handles of the NUL device
  that the kernel serves; `kill`, `sigqueue` and `killpg` send signals to
  the other processes; `setpgid`, `getpgid` and `getpgrp` use the process
  groups of the kernel. A child can run another DOS program in place of
  itself (`execve`), and `posix_spawn` (`posix_spawn.c`) forks and does
  that. In 32-bit DOS programs the library has the same kernel
  (`dpmi/kernel32.c`, `dpmi/kswitch.S`): it copies the data, the stack,
  the heap and the file table of each process to a save area, and the
  timer switches the processes in protected mode. A program that a
  process runs there runs alone, and gets temporary files in place of
  pipe ends. Without the kernel, and in the other targets, `fork` and `pipe`
  fail with `ENOSYS` and `waitpid` with `ECHILD`; `posix_spawn` runs the
  program to its end, and `waitpid` then gives its exit code.
  Terminal attributes fail with `ENOTTY`. `execve` and the other `exec`
  functions run the program and exit with its exit code (refer to
  "Programs, drives and the BIOS" below).
- `getentropy` (`getentropy.c`), which seeds `arc4random`, mixes timing
  noise into a sponge built on the ChaCha permutation: the DOS date and
  time, the BIOS tick count, the PSP and the stack pointer (on Windows,
  the tick count, task and instance instead of the BIOS ticks and the
  PSP), then a few hundred readings of timer channel 0 (1.19 MHz), each
  after a delay loop that depends on the last reading. On a CPU with a
  time stamp counter (CPUID says so) each reading also takes RDTSC. With
  RDTSC, or in an emulator whose timer follows the host clock, the seed
  is hard to guess; on an 8088 PC,
  whose CPU and timer share one crystal, mostly gives the moment the
  program started, which an attacker who knows it well can guess.
- Signals, `raise` and `sysconf` come from `libos/fallback`.
- The UNIX 98 (XSI) calls, for example `ftw`, `glob`, `wordexp`, `uname`,
  `syslog` and the user and process IDs, are described in
  [doc/msdos-posix.md](../../doc/msdos-posix.md).
- `halloc(n, size)` and `hfree` (`halloc.c`, declared in `<malloc.h>`
  for every model but tiny) allocate zeroed blocks of up to 1 MiB with
  INT 21h function 48h, last fit, and free them with function 49h. DOS
  gives an .EXE all of its memory, so when no free memory is left the
  first `halloc` shrinks the program's block with function 4Ah: to the end
  of the heap, or in the huge models by the size of the block, lowering
  the end of the heap.
- `dosmem.c` gets memory from DOS for `halloc` and the far heap; the
  tiny model gives up all but its 64 KiB segment. `farstring.c` has the
  far string functions (`_fmemcpy`, `_fstrlen` and the rest), `farheap.c`
  the far heap (`_fmalloc`: arenas of `arena.h` in segments from DOS or
  `GlobalAlloc` with near data, `malloc` with far data), and
  `nearheap.c` the near heap (`_nmalloc`: `malloc` with near data, the
  Windows local heap, or an arena in `__msdos_near_heap` in DGROUP,
  `nearheapsize.c`).

## Interrupt handlers and resident programs

`<dos.h>` and `<i86.h>` (in `libc/machine/i8086`) have what Open Watcom
and Microsoft C have for interrupt handlers and TSRs, for DOS programs:

- `_dos_getvect(n)` and `_dos_setvect(n, handler)` (`dosvect.c`) read and
  set interrupt vector `n` with INT 21h functions 35h and 25h. Handlers
  are `void (__interrupt __far *)()`.
- `_dos_keep(status, paras)` (`dosvect.c`) ends the program and keeps
  `paras` paragraphs of it, from the PSP, resident (INT 21h function 31h).
  With 0 it keeps the program up to the end of its heap (the break of
  `sbrk`), which covers the code, the data and anything allocated so far;
  the stack of a .COM, at the top of its segment, is given back, since
  interrupt handlers run on the stack of the program they interrupt. Other
  DOS blocks (`halloc`, the far heap) stay allocated. `atexit` functions
  and destructors do not run.
- `_chain_intr(handler)` (`chainintr.S`), from an `__interrupt` function,
  restores the registers it saved, with any changes made to them, and
  jumps to `handler` as if the interrupt had gone there. It finds the
  saved registers at the interrupt function's BP.
- `union INTPACK` (`<i86.h>`) is the layout of the saved registers that an
  `__interrupt` function can take as its parameter. `_disable()` and
  `_enable()` are CLI and STI; `MK_FP`, `FP_SEG` and `FP_OFF` make and
  split far pointers. `_psp` is the PSP segment.

## The console and Turbo C helpers

`<conio.h>` (in `libc/machine/i8086`) has the text console functions of
Turbo C and Microsoft C, for DOS programs:

- `conio.c` keeps the text window, the attribute and the cursor in
  `struct __conio` (`conio-local.h`), which it reads from the BIOS data
  area on first use and after `textmode`. Output (`putch`, `cputs`,
  `clrscr`, `clreol`, `insline`, `delline`) writes straight to video
  memory at B800h (B000h in mode 7), wraps at the window's edge and
  scrolls the window unless `_wscroll` is 0; it moves the BIOS cursor to
  match after each call. `\a`, `\b`, `\r` and `\n` act as on a terminal.
- `cprintf.c` has `cprintf` and `vcprintf`, through a tinystdio stream
  (`FDEV_SETUP_STREAM`) that writes with `putch`.
- `context.c` has `gettextinfo`, `textmode` (`C4350` loads the 8x8 font
  for 43 or 50 lines), `_setcursortype`, `gettext`, `puttext` and
  `movetext`.
- `conin.c` reads the keyboard with INT 21h function 07h (`getch`,
  without echo or Ctrl+C checks; extended keys come as 0 and the scan
  code) and 0Bh (`kbhit`), and has `ungetch`, `cgets`, `cscanf` and the
  line editing of `getpass`, which `getpass.c` uses in place of the POSIX
  one so the password is read from the console without echo.

`<i86.h>` and `<dos.h>` also have:

- `int86`, `int86x`, `intdos`, `intdosx` and `segread` (`int86.c`) with
  `union REGS` and `struct SREGS`. They call `__msdos_intr` (`intr.S`),
  which loads the registers from a block, calls the interrupt through its
  vector with an IRET frame (so any interrupt number works without
  self-modifying code), and stores the registers and flags back.
- `delay(ms)` (`delay.c`) counts down the PIT's channel 0, so it is
  accurate to the millisecond without calibration; `sound(hz)` and
  `nosound()` drive the speaker through channel 2.
- `inportb`, `inport`, `outportb`, `outport`, `peek`, `peekb`, `poke`,
  `pokeb`, `getvect`, `setvect`, `disable` and `enable`, the Turbo C names
  of the port, memory and interrupt helpers.

## Programs, drives and the BIOS

These headers (in `libc/machine/i8086`) have the functions of Microsoft C
and Turbo C with the same names:

- `<process.h>` (`spawn.c`, `execvpe.c`, `system.c`, `cexit.c`): the
  `spawn` functions use INT 21h function 4Bh. `P_WAIT` runs the program
  and returns its exit code (function 4Dh), and `P_OVERLAY` runs it and
  then exits with that code. `P_NOWAIT` forks with the process kernel and
  runs the program in the child; without the kernel it fails with
  `EINVAL`. Before the child runs, the program gives
  the memory that its heap does not use back to DOS
  (`__msdos_release_memory` in `dosmem.c`). A name without an extension
  gets `.COM` and then `.EXE`. The `p` functions look in the current
  directory and then in the directories of `PATH` (separated by `;`).
  The arguments go to the child as a command tail of at most 126 bytes,
  quoted as `start.c` splits them. The environment block has the program
  path after it (DOS 3 and later). The `exec` functions are `spawn` with
  `P_OVERLAY`. `system` runs `COMSPEC` (or `COMMAND.COM` from the `PATH`)
  with `/C`, and returns the exit code times 256, as `waitpid` gives a
  status. `_cexit` does the work of `exit` but returns. On 16-bit
  Windows these functions fail with `ENOSYS`.
- `<direct.h>` and `<dir.h>` (`drive.c`, `find.c`, `fnsplit.c`):
  `_getdrive`, `_chdrive`, `getdisk` and `setdisk` use INT 21h functions
  19h and 0Eh; `_getdcwd` and `getcurdir` use function 47h. `findfirst`
  and `findnext` use functions 4Eh and 4Fh with the `struct ffblk` as the
  disk transfer area, and then set the old disk transfer area again.
  `fnsplit`, `fnmerge` and `searchpath` work on the strings and use
  `access`. `mkdir` with one argument is `_mkdir`; a macro sends a call
  with two arguments to the POSIX `mkdir`.
- `<bios.h>` (`bios.c`): `_bios_disk`, `_bios_equiplist`, `_bios_keybrd`,
  `_bios_memsize`, `_bios_printer`, `_bios_serialcom` and
  `_bios_timeofday` call INT 13h, 11h, 16h, 12h, 17h, 14h and 1Ah with
  `int86`. The Turbo C names (`biosdisk`, `bioskey` and the others) are
  inline functions that call them.
- `<xms.h>` (`xms.c`, `farcall.S`): a client of XMS 2.0 and 3.0. INT 2Fh
  functions 4300h and 4310h find the driver. `__msdos_farcall` calls its
  entry point with a far call. The functions allocate, lock, unlock,
  resize and free extended memory blocks, move data (also odd lengths),
  and control the A20 line, the HMA and the UMBs. A 16-bit program uses
  the 16-bit functions, so a block has at most 65535 KiB.
- `<ems.h>` (`ems.c`): a client of EMS 3.2 and 4.0 through INT 67h. The
  device name `EMMXXXX0` at the segment of the INT 67h vector shows that
  a manager is installed.
- `<alloc.h>` (`alloc.c`): `farmalloc`, `farcalloc`, `farrealloc` and
  `farfree` are inline functions on the far heap (`_fmalloc`), for blocks
  of at most 0xFFE0 bytes. `coreleft` gives the room left in the heap of
  `malloc`, `farcoreleft` the largest free DOS block and the memory that
  the program can give back, and `brk` moves the end of the heap.
- `<mem.h>`: `movmem` and `setmem` are inline functions on the far
  string functions. `<mem.h>` includes `<string.h>`, which declares
  `memicmp` and `movedata`.

## DOS calls, files and heaps

These files have the other DOS functions of Microsoft C and Turbo C:

- `dosapi.c`: the `_dos_` functions of `<dos.h>`. Each one does one
  INT 21h call and gives 0 or the DOS error code. `_dos_creat` writes 0
  bytes after the call, because some DOS versions do not make the file
  length 0. `_dosexterr` and `dosexterr` use function 59h, which changes
  BP and DS. Thus the inline assembly keeps these registers. `bdos` is
  also in this file.
- `dosmem.c`: `__msdos_allocmem` does function 48h. When the call fails,
  it gives the unused memory of the program back to DOS (`shrink_program`)
  and tries again. A request for 0xFFFF paragraphs gets the size of the
  largest block, so it does not shrink the program.
- `dosbor.c`: the Turbo C functions of `<dos.h>`. The Turbo C `getdate`
  has the library name `__dos_getdate`, because POSIX `getdate` has a
  different interface. `<dos.h>` declares `getdate` with an assembler
  name when `_XOPEN_SOURCE` is less than 500. `absread` and `abswrite`
  call `__msdos_absio` (`absio.S`). This function does INT 25h or INT
  26h and removes the flags that DOS leaves on the stack. When DOS gives
  error 0207h, or the sector number is more than 65535, the functions use
  the packet form.
- `harderr.c`: `_harderr` and `harderr` install an INT 24h handler. The
  handler calls the user function, and `_hardresume` and `_hardretn` go
  back to the handler with `longjmp`. `ctrlbrk` installs an INT 23h
  handler. When the user function gives 0, the handler goes to the old
  handler, and the program stops.
- `dosio.c`: the functions of `<io.h>`: `filelength`, `chsize`, `eof`,
  `tell`, `locking`, `lock`, `unlock`, `_open`, `_creat`, `creatnew`,
  `creattemp`, `_read`, `_write`, `_close`, `_chmod`, `getftime`,
  `setftime` and `ioctl`. `open.c` has `sopen`, which puts the sharing
  mode of `<share.h>` in AL of function 3Dh, and `umask`.
- `ftime.c`: `ftime` and `stime`.
- `heapwalk.c`: `_heapchk`, `_heapset`, `_heapwalk`, `_heapmin` and
  `_expand` on the heap of `malloc`, and the Turbo C `heapcheck`,
  `heapwalk` and the other check functions. They read the chunks of
  picolibc malloc from `__malloc_sbrk_start` to `__malloc_sbrk_top`, and
  the free list.
- `nearheap.c` and `farheap.c`: the `_nheap` and `_fheap` functions,
  `_nexpand`, `_fexpand`, `_freect`, `_memavl`, `_memmax` and the Turbo C
  `farheap` functions. The heaps of `arena.h` have a size word for each
  block, with an in-use bit, and a 0 word at the end. With far data
  pointers, the far heap is the heap of `malloc`.
- `basedheap.c`: the based heap of Microsoft C. Each heap is an
  `arena.h` heap at offset 0 of a DOS segment.
- `stack.c`: `stackavail`. The low end of the stack is
  `__msdos_stack_low` (the end of the BSS in `crt0.S`). On Windows, the
  low end is the word at DGROUP:000Ah.
- `matherr.c` and `_matherr.c`: the default `matherr` and `_matherr`.
  They return 0. `<math.h>` declares them and `struct exception`, for
  programs of the DOS compilers. The math functions do not call them.
- `nearstring.c` and `dosstdlib.c`: the extensions of `<string.h>` and
  `<stdlib.h>`. `onexit` uses `on_exit`.
- `fp87.c` and `fp87s.S`: `_control87`, `_clear87`, `_status87` and
  `_fpreset` of `<float.h>`. When the computer has no x87, they use a
  control word and a status word in memory. The x87 instructions are in
  an assembly file, because inline assembly with memory operands does
  not compile in the models with far data. The declarations are in
  `libc/machine/i8086/x87/float.h`. The install puts this file in the
  `include` directory as `float.h`. The `float.h` of clang includes it
  with `#include_next`, and defines the `FLT_`, `DBL_` and `LDBL_`
  macros. The file is not in `libc/machine/i8086`, because then the
  library sources would get it in place of the `float.h` of clang.

## 16-bit Windows

The same code builds for `i8086-pc-win16` (the cross files
`scripts/cross-clang-i8086-win16-<model>.txt`, for small, medium, compact
and large), where `__WINDOWS__` is defined. Windows programs call DOS for
files and the clock, so the system calls above work unchanged; the
startup code and the heap differ:

- `crt0.S` calls `InitTask`, which sets up the program (DS is DGROUP and
  SS is DS), clears BSS, saves the instance handles and `nCmdShow`, calls
  `WaitEvent` and `InitApp` and goes on to `__msdos_start` as on DOS. The
  first 16 bytes of DGROUP are left free for Windows. There is no stack of
  the program's own; the linker's `option stack` sets its size.
- The heap (`win16.c`) is one `GlobalAlloc` block of up to 64 KiB in the
  compact and large models, or a `LocalAlloc` block in DGROUP in small and
  medium.
- `argv[0]` comes from `GetModuleFileName`. The command line is the PSP
  tail, as on DOS.
- `winmain.c` has a `main` that calls `WinMain(hInstance, hPrevInstance,
  lpCmdLine, nCmdShow)`, for programs without a `main` of their own.
- `libentry.S` is a DLL's startup code (`libentry.obj`): it sets up the
  local heap with `LocalInit`, clears BSS and calls `__win16_libstart`,
  which runs the constructors and calls `LibMain` (a default one returning
  1 is in `libmain.c`). `WEP` (`wep.c`) runs the destructors.
- `_exit` is INT 21h function 4Ch, which Windows handles for programs.

## 32-bit DOS

With the cross file `scripts/cross-clang-i386-msdos.txt` (host CPU family
`x86`), `-Dos-msdos=true` builds the library for 32-bit DOS programs
(`i386-pc-msdos`). Build it with `-Dsingle-thread=true` and
`-Dthread-local-storage=false`: the threads of `dpmi/thread.c` are
cooperative, so the library needs no locks. The programs are LE
executables in flat protected mode. The DOS/32A extender is the stub of
each executable, so a program needs no separate extender or DPMI host.

DOS/32A starts the program with CS, DS and SS flat (base 0). Thus a
pointer is a linear address, and DOS memory below 1 MB is at its linear
address: the VGA memory is at `(char *)0xA0000`, and `MK_FP(seg, off)` of
`<i86.h>` gives `seg * 16 + off`.

- **System calls.** The C files of 16-bit DOS make the DOS calls, with
  32-bit registers (`struct __msdos_regs` in `local-msdos.h`). DOS/32A
  translates the DOS calls that have pointers in DS:EDX, DS:ESI and
  ES:EDI. The calls that it does not translate (INT 21h function 60h)
  go to real mode through a transfer buffer in DOS memory
  (`dpmi/int21.c`).
- **Programs** (`<process.h>`: the `spawn` functions, the `exec`
  functions and `system`). DOS runs the child in real mode. `spawn.c`
  puts the path, the command tail and the parameter block in the
  transfer buffer, and the environment in a block of DOS memory. Then it
  calls INT 21h function 4Bh with `__dpmi_int`. After the child, it sets
  the real-mode vector of INT 22h again, because DOS changes it. The
  child can use only the DOS memory that is free.
- **Startup** (`dpmi/crt0.S`, `dpmi/start.c`). crt0 keeps the PSP
  selector that DOS/32A gives in ES. The start code reads the command
  line from the PSP, and the environment through its selector at
  PSP:2Ch.
- **The heap** is one block of DPMI memory (function 0501h): the largest
  free block less 1/8 (at most 256 KiB), up to 256 MiB.
- **`<dpmi.h>`** has DPMI functions with the names of DJGPP: real-mode
  interrupts with `__dpmi_regs`, DOS memory, physical address mapping
  (for a linear frame buffer or the registers of a PCI card), memory
  locks and interrupt vectors.
- **`<xms.h>` and `<ems.h>`** are the ones of 16-bit DOS. `xms.c` calls
  the driver with function 0301h (`__dpmi_simulate_real_mode_procedure_retf`)
  and copies data through the transfer buffer. With XMS 3.0 it uses the
  32-bit functions (88h, 89h, 8Eh and 8Fh). `ems.c` calls INT 67h with
  function 0300h. DOS/32A takes all extended memory at startup unless the
  program sets a limit (`DOS32A=/EXTMEM:KIB`, or the limit in the ID32
  block of the stub).
- **`<i86.h>`** has `int386`, `int386x`, `intdos`, `intdosx` and
  `segread`, as in Open Watcom (`int86` is a name for `int386`).
  **`<dos.h>`** has the I/O ports (also `inportl` and `outportl`),
  `peek` and `poke` at a segment:offset, `delay`, `sound` and `_psp`.
  `<conio.h>` is the one of 16-bit DOS.
- **Threads** (`<pthread.h>`, `dpmi/thread.c` and `dpmi/switch.S`). DOS
  has no threads, so the library switches them. The threads are
  cooperative: a thread runs until it calls a function that waits
  (`pthread_join`, `pthread_mutex_lock` on a locked mutex,
  `pthread_cond_wait`, `sched_yield`, `sleep`, `usleep` or
  `nanosleep`). Each thread has a stack from `malloc` (64 KiB if the
  attributes give no size). When no other thread can run, a wait gives
  the time slice to the host (INT 2Fh, AX=1680h).
- **Atomic operations** on 64-bit values and the generic `__atomic_*`
  calls are in `../unix/unix-atomic.c`. The threads are cooperative, so plain
  operations are atomic. Do not use them on a value that an interrupt
  handler also changes.
- **Thread-local variables** use emulated TLS: clang calls
  `__emutls_get_address` (`../unix/unix-emutls.c`), which keeps a copy of each
  variable for each thread with a key of `<pthread.h>`.

Not in 32-bit DOS: the far heap and huge memory (all memory is flat),
`int86` with real-mode segment registers (use `__dpmi_int`), interrupt
handlers with `_dos_setvect` and resident programs.

The programs use x87 instructions for floating point. A 386 or 486SX
without a coprocessor needs `-msoft-float`.
