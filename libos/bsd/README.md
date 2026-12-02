# picolibc on the BSDs

This directory has the BSD layer for static programs: startup code and
system calls for FreeBSD, NetBSD and OpenBSD. It is for the BSD targets
of the [clang-retro LLVM toolchain](https://github.com/clang-retro/llvm).
The layer goes into `libc.a`, with `crt1.o` (and `rcrt0.o` for OpenBSD).
A program needs nothing more from picolibc. The layer uses no BSD headers
or libraries: `local-bsd.h` has the system calls that it makes.

| CPU | FreeBSD | NetBSD | OpenBSD | Library flags |
|---|---|---|---|---|
| 32-bit x86 (`i386`) | yes | yes | yes | `-march=i486` |
| x86-64 (`x86_64`) | yes | yes | yes | |
| 32-bit PowerPC (`powerpc`) | yes | yes | yes | |
| 68020 and later (`m68k`) | | yes | | `-m68020 -mcmodel=large` |
| SPARC V8 (`sparc`) | | yes | yes | `-mcpu=v8` |
| MIPS I, o32 (`mips`, `mipsel`) | | yes | | `-march=mips1` |

The BSD is the one that the compiler targets. unix-sdk tests the layer
in bsdrun (32-bit x86) and on the real kernels of the BSDs in QEMU. See
unix-sdk's `docs/bsd-running.md`.

## Building

With clang, `llvm-ar` and the other LLVM tools on `PATH`:

```sh
meson setup build-netbsd \
    --cross-file scripts/cross-clang-x86_64-unknown-netbsd.txt \
    -Dos-bsd=true -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=true -Dsingle-thread=true \
    -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-netbsd
ninja -C build-netbsd install
```

There is a cross file `scripts/cross-clang-<cpu>-unknown-<bsd>.txt` for
each target. unix-sdk's `bsd/build-sysroot.sh` puts the library and
compiler-rt's builtins into a sysroot with the layout that clang's BSD
drivers expect.

## What it does

- `crt1-<cpu>.S` gets the stack that the kernel sets up. It calls
  `__bsd_start` in `start.c`, or `__bsd_start_args` on PowerPC, where
  the kernel gives `argc`, `argv` and the environment in registers.
  `start.c` sets `environ`, runs the static constructors and calls
  `main`. `bsd-asm-notes.h` has the `.note.netbsd.ident` and
  `.note.openbsd.ident` notes. NetBSD's and OpenBSD's kernels need them.
- `syscall-<cpu>.S` makes the system calls. `__bsd_syscall` takes the
  call number and six arguments. It returns the result, or calls
  `__bsd_error` on failure, which sets `errno` (`error.c`) and returns
  -1. `__bsd_syscall64` is the same code: it returns a 64-bit result,
  which `lseek` needs, in the two result registers.

  | CPU | Trap | Number | Arguments | Failure |
  |---|---|---|---|---|
  | i386 | `int $0x80` | `eax` | stack | carry flag |
  | x86_64 | `syscall` | `rax` | `rdi`, `rsi`, `rdx`, `r10`, `r8`, `r9` | carry flag |
  | m68k | `trap #0` | `d0` | stack | carry flag |
  | powerpc | `sc` | `r0` | `r3` to `r8` | `cr0` summary overflow |
  | sparc | `ta 0` | `g1` | `o0` to `o5` | carry flag |
  | mips | `syscall` | `v0` | `a0` to `a3`, stack | `a3` not zero |

- On 32-bit CPUs other than x86, the kernel aligns a 64-bit argument
  (the `off_t` of `lseek`) to an even register or stack word.
  `__BSD_ALIGN64` in `local-bsd.h` selects this.
- FreeBSD: the layer uses the old `stat` (188) and `lseek` (199), which
  FreeBSD 12 and 7 and later keep under `COMPAT_FREEBSD11` and
  `COMPAT_FREEBSD6`. The GENERIC kernels have both. On 64-bit CPUs,
  `time_t` has 64 bits. On PowerPC, FreeBSD 12.0 changed `time_t` from 32
  bits to 64 bits: at startup `freebsd.c` reads `kern.osreldate` with
  `sysctl` and `stat.c` and `gettimeofday` use the layout of that
  release.
- NetBSD: `stat` is `__stat13` (278), and `gettimeofday` has a 32-bit
  `time_t`. NetBSD 3.0 and 5.0 and later keep them under `COMPAT_30` and
  `COMPAT_50`, which the GENERIC kernels have.
- OpenBSD keeps no old system calls. It changed the numbers of `stat`,
  `fstat`, `lstat`, `gettimeofday`, `kill` and `lseek`, and the layout of
  `struct stat` and `struct timeval`, in 3.6, 5.5, 5.9 and 7.1. At
  startup `openbsd.c` reads `kern.osrevision` with `sysctl` (call 202 in
  all releases) and sets `__obsd_era`, which selects the numbers and the
  layouts. Thus one program runs on OpenBSD 3.4 to the current release.
- OpenBSD 7.5 and later: `bsd-asm-pinsyscalls.h` makes a `.openbsd.syscalls`
  section, which gives the address of the trap for each call number that
  the library uses. lld makes the `PT_OPENBSD_SYSCALLS` header from it.
  Without it, the kernel stops a static program at its first system
  call.
- OpenBSD static PIE: `crt1-<cpu>.S` built with `-DRCRT0` is `rcrt0.o`,
  which clang links for a static PIE (the default on OpenBSD). It
  applies the program's relative relocations before it calls C code.
  On m68k there is no `rcrt0.o` code: a link without `-no-pie` fails.
- `openbsd.c` also has `__guard_local` (in `.openbsd.randomdata`, which
  the kernel fills with random bytes) and `__stack_smash_handler`. clang
  uses them for the stack protector on OpenBSD.
- Files: `open` (with the BSD `O_` flag values), `read`, `write`, `lseek`
  (64-bit offsets), `close`, `stat`, `lstat`, `fstat`, `isatty`
  (`TIOCGETA`), `unlink`, `rename`, `mkdir`, `rmdir`, `chdir`, `access`.
- `sbrk` grows the heap from the end of the bss with `break`.
- `getpid`, `kill`, `gettimeofday`, `_exit`.
- The UNIX 98 calls (signals, `fork`, `exec`, `termios`, `mmap`, System
  V IPC, threads and the other calls) are in the `bsd-*.c` files and in
  `libos/unix`. Refer to [doc/unix-layer.md](../../doc/unix-layer.md).

## Limits

- OpenBSD before 5.7 cannot run a static PIE: link with `-no-pie` for
  those releases. A `-current` snapshot between releases can have new
  system call numbers before `kern.osrevision` changes.
- A FreeBSD 12 or later kernel without `COMPAT_FREEBSD11` cannot run the
  programs, because they use the old `stat`.
- 64-bit SPARC, 64-bit PowerPC and 64-bit MIPS are not done yet.
