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
| `unix-xsi.c` | `tempnam`, `getw`, `putw`, `insque`, `remque`, `wcswcs`, `confstr`, `initstate`, `setstate`, `ctermid`, `cuserid`, `ttyslot`, `grantpt`, the `dlopen` stubs |

The DOS layer installs the headers of these calls: `<ftw.h>`,
`<syslog.h>`, `<regexp.h>`, `<re_comp.h>`, `<nl_types.h>`, `<fmtmsg.h>`,
`<utmpx.h>`, `<varargs.h>`, `<dlfcn.h>` and `<sys/utsname.h>`.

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

`ctermid` gives `CON`, the DOS console. `gets` is declared for
`_XOPEN_SOURCE` values less than 700, as in UNIX 98.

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
