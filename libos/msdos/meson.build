#
# SPDX-License-Identifier: BSD-3-Clause
#
# Copyright © 2026 clang-retro contributors
#
# Redistribution and use in source and binary forms, with or without
# modification, are permitted provided that the following conditions
# are met:
#
# 1. Redistributions of source code must retain the above copyright
#    notice, this list of conditions and the following disclaimer.
#
# 2. Redistributions in binary form must reproduce the above
#    copyright notice, this list of conditions and the following
#    disclaimer in the documentation and/or other materials provided
#    with the distribution.
#
# 3. Neither the name of the copyright holder nor the names of its
#    contributors may be used to endorse or promote products derived
#    from this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
# "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
# LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
# FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
# COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
# INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
# (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
# SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
# HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
# STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
# ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
# OF THE POSSIBILITY OF SUCH DAMAGE.

# DOS (INT 21h) system calls and startup code for i8086. These go into
# libc itself, so a program links with crt0.obj and libc only.

has_os_library = true
has_os_posix = true
has_os_fileio = true

# The XSI calls of the UNIX layer that use only POSIX calls. 16-bit and
# 32-bit DOS share them with IRIX, Solaris and the BSDs.
srcs_os_msdos_unix = [
  'unix-aio.c',
  'unix-crypt.c',
  'unix-ftw.c',
  'unix-glob.c',
  'unix-nls.c',
  'unix-regex.c',
  'unix-signal.c',
  'unix-syslog.c',
  'unix-termios.c',
  'unix-timer.c',
  'unix-wordexp.c',
  'unix-xsi.c',
]
src_os_msdos_unix = []
foreach f : srcs_os_msdos_unix
  src_os_msdos_unix += files('..' / 'unix' / f)
endforeach

# The headers of these calls.
if really_install
  install_headers(['../../libc/machine/i8086/pthread.h',
                   '../unix/include/aio.h', '../unix/include/fmtmsg.h', '../unix/include/ftw.h',
                   '../unix/include/mqueue.h', '../unix/include/semaphore.h',
                   '../unix/include/stropts.h', '../unix/include/ucontext.h',
                   '../unix/include/nl_types.h', '../unix/include/re_comp.h',
                   '../unix/include/regexp.h', '../unix/include/syslog.h', '../unix/include/ulimit.h',
                   '../unix/include/utmpx.h', '../unix/include/varargs.h'],
                  install_dir: include_dir)
  install_headers(['../unix/include/sys/ipc.h', '../unix/include/sys/msg.h',
                   '../unix/include/sys/sem.h', '../unix/include/sys/shm.h',
                   '../unix/include/sys/utsname.h'], install_dir: include_dir / 'sys')
  # The stubs of dlopen and the others are in unix-xsi.c.
  if not enable_libdl
    install_headers('../../libc/include/dlfcn.h', install_dir: include_dir)
  endif
endif

if host_machine.cpu_family() == 'x86'
  # 32-bit DOS (i386-pc-msdos): flat protected mode under the DOS/32A
  # extender. The DOS calls are the ones of 16-bit DOS, with 32-bit
  # registers and flat pointers (see local-msdos.h); the startup code, the
  # heap, the interrupt calls and DPMI are in dpmi/.
  srcs_os_msdos = [
    '_exit.c',
    'abort.c',
    'access.c',
    'chdir.c',
    'chmod.c',
    'clock_getres.c',
    'clock_gettime.c',
    'close.c',
    'conin.c',
    'conio.c',
    'context.c',
    'cprintf.c',
    'delay.c',
    'dirent.c',
    'dosmktime.c',
    'dostime.c',
    'dup.c',
    'dup2.c',
    'error.c',
    'execve.c',
    'execvpe.c',
    'fdflags.c',
  'fdops.c',
    'fork.c',
    'fstat.c',
    'ftime.c',
    'getcwd.c',
    'getentropy.c',
    'getpass.c',
    'getpid.c',
    'ids.c',
    'ipc.c',
    'itimer.c',
    'gettimeofday.c',
    'getuid.c',
    'isatty.c',
    'isdevice.c',
    'link.c',
    'lseek.c',
    'lstat.c',
    'mman.c',
    'nanosleep.c',
    'mkdir.c',
    'open.c',
    'pipe.c',
    'posix_spawn.c',
    'posixcalls.c',
    'read.c',
    'realpath.c',
    'rename.c',
    'rmdir.c',
    'sbrk.c',
    'setmode.c',
    'sigcore.c',
    'spawn.c',
    'stat.c',
    'statvfs.c',
    'system.c',
    'termios.c',
    'times.c',
    'truncate.c',
    'uname.c',
  'unlink.c',
    'utime.c',
    'waitpid.c',
    'write.c',
    'ems.c',
    'xms.c',
    'dpmi' / 'dpmi.c',
    'dpmi' / 'int21.S',
    'dpmi' / 'int21.c',
    'dpmi' / 'kernel32.c',
    'dpmi' / 'kswitch.S',
    'dpmi' / 'sigint.S',
    'kernel.c',
    'ksession.c',
    # Atomic operations, thread-local variables, getcontext and the others
    # of the UNIX layer, which has the code for each CPU.
    '..' / 'unix' / 'unix-atomic.c',
    '..' / 'unix' / 'unix-context.S',
    '..' / 'unix' / 'unix-emutls.c',
    '..' / 'unix' / 'unix-ucontext.c',
    'dpmi' / 'int386.S',
    'dpmi' / 'int386.c',
    'dpmi' / 'start.c',
    'dpmi' / 'switch.S',
    'thread.c',
  ]

  srcs_os_msdos_fallback = [
    'fpathconf.c',
    'pathconf.c',
    'sysconf.c',
  ]

  srcs_libos += srcs_os_msdos + srcs_os_msdos_fallback

  src_os_msdos = files(srcs_os_msdos) + src_os_msdos_unix
  foreach f : srcs_os_msdos_fallback
    src_os_msdos += files('..' / 'fallback' / f)
  endforeach

  if really_install
    install_headers(['dpmi/include/dos.h', 'dpmi/include/dpmi.h', 'dpmi/include/i86.h',
                     '../../libc/machine/i8086/conio.h', '../../libc/machine/i8086/io.h',
                     '../../libc/machine/i8086/ems.h', '../../libc/machine/i8086/xms.h',
                     '../../libc/machine/i8086/process.h'],
                    install_dir: include_dir)
    install_headers('../../libc/machine/i8086/sys/fdops.h', install_dir: include_dir / 'sys')
  endif

  foreach params : targets
    target = params['name']
    target_dir = params['dir']
    target_c_args = params['c_args']

    instdir = join_paths(lib_dir, target_dir)

    custom_target('crt0' + target,
                  input : 'dpmi' / 'crt0.S',
                  output : 'crt0.o',
                  command : cc.cmd_array() + target_c_args + c_args +
                            ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                  install : really_install,
                  install_dir : instdir,
                  build_by_default : true)
  endforeach
  subdir_done()
endif

srcs_os_msdos = [
  '_exit.c',
  'abort.c',
  'access.c',
  'absio.S',
  'alloc.c',
  'basedheap.c',
  'bios.c',
  'cexit.c',
  'chdir.c',
  'dosapi.c',
  'dosbor.c',
  'dosio.c',
  'dosstdlib.c',
  'drive.c',
  'execvpe.c',
  'find.c',
  'ftime.c',
  'matherr.c',
  '_matherr.c',
  'fnsplit.c',
  'posix_spawn.c',
  'spawn.c',
  'stack.c',
  'system.c',
  'conin.c',
  'conio.c',
  'context.c',
  'cprintf.c',
  'delay.c',
  'clock_getres.c',
  'clock_gettime.c',
  'close.c',
  'dup.c',
  'dup2.c',
  'emutls.c',
  'error.c',
  'farheap.c',
  'farstring.c',
  'fdflags.c',
  'fdops.c',
  'execve.c',
  'fork.c',
  'fp87.c',
  'fp87s.S',
  'fstat.c',
  'getcwd.c',
  'getentropy.c',
  'getpass.c',
  'getpid.c',
  'ids.c',
  'ipc.c',
  'itimer.c',
  'gettimeofday.c',
  'getuid.c',
  'halloc.c',
  'heapwalk.c',
  'harderr.c',
  'int21.S',
  'int21c.c',
  'int86.c',
  'intr.S',
  'isatty.c',
  'isdevice.c',
  'kernel.c',
  'ksession.c',
  'lseek.c',
  'mkdir.c',
  'msize.c',
  'dosmktime.c',
  'dosmem.c',
  'dosvect.c',
  'chainintr.S',
  'nanosleep.c',
  'switch.S',
  'thread.c',
  '..' / 'unix' / 'unix-context.S',
  '..' / 'unix' / 'unix-ucontext.c',
  'nearheap.c',
  'nearheapsize.c',
  'nearstring.c',
  'open.c',
  'pipe.c',
  'posixcalls.c',
  'read.c',
  'rename.c',
  'rmdir.c',
  'sbrk.c',
  'setmode.c',
  'sigcore.c',
  'start.c',
  'stat.c',
  'termios.c',
  'dostime.c',
  'times.c',
  'uname.c',
  'unlink.c',
  'unwindtop.c',
  'waitpid.c',
  'wep.c',
  'win16.c',
  'winmain.c',
  'libmain.c',
  'dllframe.c',
  'dllframesize.c',
  'write.c',
  'ems.c',
  'farcall.S',
  'xms.c',
  'chmod.c',
  'dirent.c',
  'link.c',
  'lstat.c',
  'mman.c',
  'realpath.c',
  'statvfs.c',
  'truncate.c',
  'utime.c',
]

# sysconf and pathconf come from the fallback library. The signals are in
# sigcore.c and itimer.c, and the signal calls of the UNIX layer.
srcs_os_msdos_fallback = [
  'fpathconf.c',
  'pathconf.c',
  'sysconf.c',
]

srcs_libos += srcs_os_msdos + srcs_os_msdos_fallback

# printf and scanf entry points with the integer and long long variants,
# which the compiler calls when a format string needs no more.
srcs_os_msdos_iovariant = []
foreach func : ['printf', 'fprintf', 'sprintf', 'snprintf', 'asprintf',
                'scanf', 'fscanf', 'sscanf']
  foreach variant : ['i', 'l']
    srcs_os_msdos_iovariant += 'iovariant' / func + variant + '.c'
  endforeach
endforeach

src_os_msdos = files(srcs_os_msdos + srcs_os_msdos_iovariant) + src_os_msdos_unix
foreach f : srcs_os_msdos_fallback
  src_os_msdos += files('..' / 'fallback' / f)
endforeach

# crt0.obj for each target. Linkers for OMF cannot combine objects, so
# this is a plain object rather than a linked executable.
foreach params : targets
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']

  instdir = join_paths(lib_dir, target_dir)

  custom_target('crt0' + target,
                input : 'crt0.S',
                output : 'crt0.obj',
                command : cc.cmd_array() + target_c_args + c_args +
                          ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                install : really_install,
                install_dir : instdir,
                build_by_default : true)

  # The startup code of 16-bit Windows DLLs.
  if cc.get_define('__WINDOWS__', args : target_c_args + c_args) != ''
    custom_target('libentry' + target,
                  input : 'libentry.S',
                  output : 'libentry.obj',
                  command : cc.cmd_array() + target_c_args + c_args +
                            ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                  install : really_install,
                  install_dir : instdir,
                  build_by_default : true)
  endif
endforeach
