# picolibc on OS-9/68K and CD-RTOS

This directory has OS-9/68K support for picolibc on the `m68k-cdi` and
`m68k-os9` targets of the
[clang-retro LLVM toolchain](https://github.com/clang-retro/llvm).
CD-RTOS, the operating system of the Philips CD-i, is a version of
OS-9/68K. The layer goes into `libc.a`, with `crt0.o` and the linker
script `os9.ld`. It uses no Microware headers: `local-os9.h` has the
system call codes that it uses.

## Building

Put clang, `llvm-ar` and the other LLVM tools on `PATH`. Then use these
commands:

```sh
meson setup build-os9 \
    --cross-file scripts/cross-clang-m68k-cdi.txt \
    -Dos-os9=true -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=true -Dsingle-thread=true \
    -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-os9
ninja -C build-os9 install
```

The `build-sysroot.sh` script of
[cdi-sdk](https://github.com/clang-retro/cdi-sdk) does these steps and
installs the sysroot.

## What it does

- `crt0.S` clears the bss and keeps the module address and the
  parameter string. The code reads all data relative to `a6`, which
  the kernel sets to the data area plus 0x8000.
- `start.c` makes `argv` from the parameter string and calls `main`.
  `argv[0]` is the module name.
- `sbrk` gets one block from the kernel with `F$SRqMem`, for the
  `malloc` of picolibc. The block is `_heapsize` bytes if the program
  defines `_heapsize`. If not, it is the largest free block less 64K.
- File descriptors are OS-9 path numbers. On a terminal (SCF) path,
  `\n` is written as a carriage return, and a carriage return that is
  read becomes `\n`.
- Files: `open`, `read`, `write`, `lseek`, `close`, `stat`, `fstat`,
  `unlink`, `mkdir`, `rmdir`, `chdir`, `access`, `isatty`, `dup`, `dup2`
  and `fcntl`. OS-9 error codes become `errno` values.
- Time: `gettimeofday`, `clock_gettime`, `nanosleep` and `getpid` use
  `F$Time`, `F$Sleep` and `F$ID`.
- Signals are those of the fallback library: `raise` works.
- `os9.ld` puts the C++ exception tables (`.eh_frame` and
  `.gcc_except_table`) in the data area, because they hold absolute
  addresses. libunwind relocates `.eh_frame` when a program first
  throws an exception. The script also defines `__os9_module_base` and
  `__os9_data_base`, the link addresses of the module and of the data
  area.
- `crt0.S` calls `__os9_start` through a range thunk if the code is
  larger than 32K.
