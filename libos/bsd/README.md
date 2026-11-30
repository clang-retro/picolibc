# picolibc on the BSDs

This directory has BSD support for static programs on 32-bit x86, for
picolibc on the `i386-unknown-freebsd`, `i386-unknown-netbsd` and
`i386-unknown-openbsd` targets of the
[clang-retro LLVM toolchain](https://github.com/clang-retro/llvm):
FreeBSD from 3.0 (the first ELF release, 1998), NetBSD from 1.5 (the
first ELF release on x86, 2000) and OpenBSD from 3.4 (the first ELF
release on x86, 2003) to the current releases. The BSD is the one the
compiler targets. It goes into `libc.a` itself, with `crt1.o` (and
`rcrt0.o` for OpenBSD), so a program needs nothing else from picolibc. It
uses no BSD headers or libraries: the system calls it makes are written
out in `local-bsd.h`.

The library is built for the i486 (`-march=i486`, x87 floating point);
programs for clang's default CPU, the Pentium 4, link with it too.

Tested with bsdrun (unix-sdk's `bsd/tools/bsdrun.c`, which runs static
i386 FreeBSD, NetBSD and OpenBSD programs on Linux by translating their
system calls), and for OpenBSD on the real kernels of OpenBSD 3.4 to 8.0
in QEMU (unix-sdk's `bsd/tests/run-openbsd-vm.sh`):
`printf` with floating point, `long double`, `malloc`, files, `stat`,
errors, `argv`, `isatty`, static constructors and the exit status.

## Building

With clang, `llvm-ar` and the other LLVM tools on `PATH`:

```sh
meson setup build-freebsd \
    --cross-file scripts/cross-clang-i386-unknown-freebsd.txt \
    -Dos-bsd=true -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=true -Dsingle-thread=true \
    -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-freebsd
ninja -C build-freebsd install
```

For NetBSD, use `scripts/cross-clang-i386-unknown-netbsd.txt`, and for
OpenBSD `scripts/cross-clang-i386-unknown-openbsd.txt`.

unix-sdk's `bsd/build-sysroot.sh` puts this together with compiler-rt's
builtins into a sysroot laid out as clang's FreeBSD or NetBSD driver
expects.

## What it does

- `crt1.S` calls `__bsd_start` in `start.c` with the stack the kernel set
  up (argc, argv and the environment), which makes `argv` and `environ`,
  runs the static constructors and calls `main`. For NetBSD it also has
  the `.note.netbsd.ident` note, without which NetBSD's kernel won't run
  the program as a NetBSD one.
- System calls (`syscall-i386.S`) trap with `int $0x80`, the number in
  `eax` and the arguments on the stack, as on every BSD for x86. On
  failure the kernel sets the carry flag, and BSD error numbers become
  picolibc's `errno` values (`error.c`).
- The calls are the 4.4BSD ones every FreeBSD since 3.0 and NetBSD since
  1.5 has. On FreeBSD, `stat` (188) and `lseek` (199) are the old ones,
  which FreeBSD 12 and 7 and later keep under `COMPAT_FREEBSD11` and
  `COMPAT_FREEBSD6` (both in the GENERIC kernel). On NetBSD, `stat` is
  `__stat13` (278), and `gettimeofday` has a 32-bit `time_t`, which NetBSD
  3.0 and 5.0 and later keep under `COMPAT_30` and `COMPAT_50` (in
  GENERIC).
- Files: `open` (with the BSD `O_` flag values), `read`, `write`, `lseek`
  (64-bit offsets), `close`, `stat`, `lstat`, `fstat`, `isatty`
  (`TIOCGETA`), `unlink`, `rename`, `mkdir`, `rmdir`, `chdir`, `access`.
- `sbrk` grows the heap from the end of the bss with `break`.
- OpenBSD keeps no old system calls. It changed the numbers of `stat`,
  `fstat`, `lstat`, `gettimeofday`, `kill` and `lseek`, and the layout of
  `struct stat` and `struct timeval`, in 3.6, 5.5, 5.9 and 7.1. At
  startup `openbsd.c` reads `kern.osrevision` with `sysctl` (call 202 in
  all releases) and sets `__obsd_era`, which selects the numbers and the
  layouts. So one program runs on OpenBSD 3.4 to the current release.
- For OpenBSD 7.5 and later, `syscall-i386.S` has a `.openbsd.syscalls`
  section that names its `int $0x80` for each call number the library
  uses. lld makes the `PT_OPENBSD_SYSCALLS` header for it. Without it,
  the kernel stops a static program at its first system call.
- For OpenBSD, `crt1.S` has the `.note.openbsd.ident` note and the entry
  `__start`. Built with `-DRCRT0` it is `rcrt0.o`, which clang links for
  a static PIE (the default on OpenBSD): it applies the program's
  `R_386_RELATIVE` relocations itself before it calls C code.
- `openbsd.c` also has `__guard_local` (in `.openbsd.randomdata`, which
  the kernel fills with random bytes) and `__stack_smash_handler`, which
  clang uses for the stack protector on OpenBSD.
- `getpid`, `kill`, `gettimeofday`, `_exit`. Signals are those of the
  fallback library: `raise` works.

## Limits

- Only 32-bit x86 for now.
- FreeBSD and NetBSD are not yet tested on a real machine, only in
  bsdrun.
- OpenBSD before 5.3 cannot run a static PIE: link with `-no-pie` for
  those releases. A `-current` snapshot between releases can have new
  system call numbers before `kern.osrevision` changes.
- A FreeBSD 12 or later kernel built without `COMPAT_FREEBSD11` can't run
  the programs: they use the old `stat`.
