# picolibc on IBM AIX PS/2

This directory has support for IBM AIX PS/2 (1.1 to 1.3) on 32-bit x86
for static programs, for picolibc on the `i386-ibm-aixps2` target of the
[clang-retro LLVM toolchain](https://github.com/clang-retro/llvm).
It goes into `libc.a` itself, with `crt1.o` and the linker script
`aixps2.ld`, so a program needs nothing else from picolibc. It uses no
IBM headers or libraries: the system calls it makes are written out in
`local-aixps2.h`, with the numbers and structures of AIX PS/2 1.3's libc
and headers. The programs of AIX PS/2 1.2.1 make the same calls with the
same numbers and the same `statx` size; 1.1 is not checked.

The library is built for the i386 with x87 floating point, clang's default
for `i386-ibm-aixps2`, so it runs on every PS/2 AIX supports.

Tested with aixps2run (in [aix-sdk](https://github.com/clang-retro/aix-sdk),
a ptrace tool that runs static AIX PS/2 programs on Linux): `printf` with
floating point, `malloc`, files, directories, `stat`, `statvfs`, threads,
sleep, errors, `argv`, static constructors and the exit status. Not yet on a real AIX PS/2
system.

## Building

With clang, `llvm-ar` and the other LLVM tools on `PATH`:

```sh
meson setup build-aixps2 \
    --cross-file scripts/cross-clang-i386-ibm-aixps2.txt \
    -Dos-aixps2=true -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=true -Dsingle-thread=true \
    -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-aixps2
ninja -C build-aixps2 install
```

Copy `include/` to `<sysroot>/usr/include` and `lib/crt1.o`, `lib/libc.a`,
`lib/libm.a` and `lib/aixps2.ld` to `<sysroot>/usr/lib`, with
compiler-rt's builtins for `i386-ibm-aixps2` (with the C versions of the
`__float*di*` conversions, since compiler-rt's assembly for them uses
SSE2) as `usr/lib/libclang_rt.builtins.a`. aix-sdk's
`build-sysroot-ps2.sh` does all of this. Then:

```sh
clang --target=i386-ibm-aixps2 --sysroot=<sysroot> hello.c
```

## What it does

- clang links the program with `aixps2.ld` into an ELF file and
  `llvm-elf2coff` turns it into an i386 COFF program with AIX PS/2's
  magic (0x175). The text starts at 0x100d0 and the data at 0x400000 plus
  the end of the text modulo 4K, so that each section's address matches
  its offset in the file, as the kernel pages them in.
- `crt1.S` resets the x87 and calls `__aixps2_start` in `start.c` with the
  stack the kernel set up (argc, argv and the environment), which makes
  `argv` and `environ`, runs the static constructors and calls `main`.
- System calls go through the `lcall $7,$0` gate (`syscall-i386.S`), the
  number in `eax` and the arguments on the stack, as on SCO's systems. On
  failure the kernel sets the carry flag. The old calls have the System V
  numbers; `rename`, `gettimeofday`, `statx` and `fstatx` AIX PS/2's own.
- Error numbers are AIX PS/2's (`error.c`): System V's up to 45, BSD's
  network ones from 54, and its own `ELOOP` (85), `ENAMETOOLONG` (86),
  `ENOTEMPTY` (87) and `ENOSYS` (109).
- Files: `open`, `read`, `write`, `lseek`, `close`, `stat`, `lstat` and
  `fstat` (with `statx` and `fstatx`, which fill the first 100 bytes of
  AIX PS/2's `struct stat`, as its libc asks for), `isatty` (with the
  `TCGETA` ioctl), `unlink`, `rename`, `mkdir`, `rmdir`, `chdir`,
  `access`, `link`, `chmod`, `utimes` and `fcntl`.
- Directories: `opendir` and `readdir` read System V `getdents` (81).
  `getcwd` and `realpath` come from `libos/unix`.
- `statvfs` and `fstatvfs` use the System V `statfs` (35) and `fstatfs`
  (38) calls. `sysv386.c` in `libos/unix` holds the calls that SCO and AIX
  PS/2 share.
- `nanosleep`, `usleep` and `sleep` wait with `poll` (87). `pause` is call
  29.
- Threads: `pthread` and `ucontext` from `libos/unix` give cooperative
  user-level threads. They switch only when a thread blocks, yields or
  sleeps. Only one CPU runs them.
- `sbrk` grows the heap from the end of the bss with `brk`.
- `getpid`, `kill`, `gettimeofday` (to the microsecond), `_exit`.
  `clock_gettime` has `CLOCK_REALTIME` and `CLOCK_MONOTONIC`, which does
  not go back when the date is set back. Signals
  are those of the fallback library: `raise` works.

## Limits

- `lseek` offsets are 32 bits.
- The call numbers for `symlink`, `readlink`, `truncate`, `ftruncate` and
  `fchmod` are not known for AIX PS/2. These calls set `errno` to `ENOSYS`.
- The TCF cluster calls of AIX PS/2 (sites, `rexecve`, `migrate` and so on)
  and its shared libraries (`libc_s`) are not used.
- AIX PS/2's own `ld` puts the text in page 0, just after the headers;
  here it is 64K higher, which leaves the low pages unmapped (so null
  pointers fault) and lets the program run on Linux in aixps2run, since
  Linux maps nothing below `vm.mmap_min_addr` (64K on most distributions).
