# picolibc on the original Xbox

This directory has support for the original Xbox (2001) in picolibc. It
goes into `libc.a` itself. It calls the Xbox kernel (`xboxkrnl.exe`)
directly: the kernel calls that it makes are declared in
`local-xbox.h`. A program imports them by ordinal through
`libxboxkrnl.a` from
[clang-retro/xbox-sdk](https://github.com/clang-retro/xbox-sdk), which
also makes the XBE file from the linked PE program.

## Building

With clang, `llvm-ar` and the other LLVM tools of the
[clang-retro toolchain](https://github.com/clang-retro/llvm) on `PATH`:

```sh
meson setup build-xbox \
    --cross-file scripts/cross-clang-i686-xbox.txt \
    -Dc_std=c11 -Dos-xbox=true -Dinitfini-array=false -Dmultilib=false \
    -Dpicocrt=false -Dsemihost=false -Dtests=false -Dposix-console=true \
    -Dsingle-thread=true -Dthread-local-storage=false -Dspecsdir=none \
    --prefix=$PWD/install-xbox
ninja -C build-xbox install
```

`build-sysroot.sh` of xbox-sdk does this, and adds the compiler-rt
builtins, the kernel headers and the import library.

## What it does

- `start.c`: the kernel calls the XBE entry point `__xbox_start` on a
  small stack. `__xbox_start` makes the main thread, with the stack size
  of the XBE header. The main thread makes the drive letters, runs the
  constructors and calls `main`.
- `_exit.c`: closes the files and goes back to the dashboard with
  `HalReturnToFirmware`.
- `dirent.c`: `opendir`, `readdir` and `closedir` on
  `NtQueryDirectoryFile`.
- `files.c`: `open`, `stat`, `unlink`, `rename`, `mkdir`, `rmdir`,
  `chmod`, `truncate`, `realpath`, `chdir` and `getcwd` on `NtCreateFile`
  and the other file calls. `D:` is the directory of the XBE and `E:` is
  the data partition of the disk. Paths can use `/` or `\`, `.` and `..`.
  The file systems have no links: `link` and `symlink` fail with
  `ENOSYS`.
- `read.c`, `write.c`, `lseek.c`, `fd.c`: the file descriptors. fd 0, 1
  and 2 are the console. Console output goes to `__xbox_console_write`,
  which a program can define. The default sends it to `DbgPrint`.
- `sbrk.c`: the heap is one range of virtual memory, reserved on first
  use and committed as it grows.
- `xboxtime.c`: the time functions on `KeQuerySystemTime` and the
  performance counter, and `nanosleep` on `KeDelayExecutionThread`.
- From `libos/win32`: the constructors (`__main`) and the Microsoft C
  library string functions that the `_WIN32` headers declare.

The library is for one thread at a time (`-Dsingle-thread=true`), with
no thread-local storage.
