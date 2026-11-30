# NeXTSTEP layer

This layer lets picolibc run as the C library of static command-line
programs for NeXTSTEP 3 and OPENSTEP 4, on the 68k and the i386. Enable it
with `-Dos-nextstep=true`. The cross files are
`scripts/cross-clang-m68k-next-nextstep.txt` and
`scripts/cross-clang-i386-next-nextstep.txt`.

## Files

- `crt0.S`: the program entry, `start`. It gives the initial stack to
  `__nextstep_start`.
- `start.c`: makes `argv` and `environ`, runs the static constructors in
  `__TEXT,__constructor` and calls `main`. `exit` runs the destructors in
  `__TEXT,__destructor`.
- `syscall.S`: `__nextstep_syscall`, the 4.3BSD system call.
  - On the 68k: `trap #4`, with the number in `d0` and the arguments in
    `d1` to `d6`.
  - On the i386: `lcall $0x2b,$0`, with the number in `eax` and the
    arguments on the stack.
  - The kernel sets the carry flag when the call fails.
- `files.c`, `stat.c`: the file, process and time calls. `sbrk` uses an
  8 MB static area, because the kernel does not support `brk`.
- `error.c`: changes NeXTSTEP error numbers to picolibc error numbers.

## Limits

- Use `-Dinitfini-array=false`, because ld_classic does not know ELF
  init and fini arrays.
- ld_classic defines `__dso_handle`, so this layer replaces
  `libc/misc/dso_handle.c` with nothing.
- The layer does no Mach calls and does not use NeXT's shared libraries.
