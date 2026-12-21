#
# SPDX-License-Identifier: BSD-3-Clause
#
# Copyright © 2026 clang-retro contributors
#
# OS/2 system calls (DOSCALLS), sbrk and startup code, for 16-bit OS/2 1.x
# (i8086, OMF objects, crt0.obj) and 32-bit OS/2 2.0 and later (i386, ELF
# objects, crt0.o). These go into libc itself.
#
has_os_library = true
has_os_posix = true
has_os_fileio = true

srcs_os_os2 = [
  '_exit.c',
  'attrs.c',
  'dirent.c',
  'dllframe.c',
  'dllframesize.c',
  'dllstart.c',
  'env.c',
  'error.c',
  'execve.c',
  'execvpe.c',
  'fd.c',
  'files.c',
  'getcwd.c',
  'getpid.c',
  'link.c',
  'pipe.c',
  'popen.c',
  'process.c',
  'read.c',
  'realpath.c',
  'sbrk.c',
  'start.c',
  'statvfs.c',
  'system.c',
  'time.c',
  'write.c',
]

srcs_os_os2_fallback = [
  'fpathconf.c',
  'kill.c',
  'pathconf.c',
  'raise.c',
  'signal.c',
  'sigprocmask.c',
  'sysconf.c',
]

# Threads, __thread variables and the C library's locks. 32-bit OS/2 uses
# the threads of OS/2. 16-bit OS/2 uses the cooperative threads of the DOS
# layer (pthread.h), which are added to src_os_os2 below.
if host_machine.cpu_family() != 'i8086'
  srcs_os_os2 += ['lock.c', 'thread.c']
endif

srcs_libos += srcs_os_os2 + srcs_os_os2_fallback

src_os_os2 = files(srcs_os_os2)

# process.h: spawn and its P_ modes.
if really_install
  install_headers('include/process.h', install_dir: include_dir)
  if host_machine.cpu_family() != 'i8086'
    install_headers('include/threads.h', install_dir: include_dir)
  else
    # The cooperative threads of the DOS layer.
    install_headers('../../libc/machine/i8086/pthread.h', install_dir: include_dir)
  endif
endif

# On i8086 the compiler calls the integer (__i_printf) and long
# (__l_printf) variants of printf and scanf when the format allows; they
# are in the DOS layer's iovariant directory.
if host_machine.cpu_family() == 'i8086'
  src_os_os2 += files('..' / 'msdos' / 'thread.c', '..' / 'msdos' / 'switch.S',
                      '..' / 'msdos' / 'emutls.c', '..' / 'msdos' / 'unwindtop.c',
                      '..' / 'msdos' / 'nearheap.c', '..' / 'msdos' / 'nearheapsize.c')
  foreach func : ['printf', 'fprintf', 'sprintf', 'snprintf', 'asprintf',
                  'scanf', 'fscanf', 'sscanf']
    foreach variant : ['i', 'l']
      src_os_os2 += files('..' / 'msdos' / 'iovariant' / func + variant + '.c')
    endforeach
  endforeach
endif
foreach f : srcs_os_os2_fallback
  src_os_os2 += files('..' / 'fallback' / f)
endforeach

# OMF objects are .obj, as the Watcom linkers expect.
crt0_name = host_machine.cpu_family() == 'i8086' ? 'crt0.obj' : 'crt0.o'

foreach params : targets
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']

  instdir = join_paths(lib_dir, target_dir)

  custom_target('crt0' + target,
                input : 'crt0.S',
                output : crt0_name,
                command : cc.cmd_array() + target_c_args + c_args +
                          ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                install : really_install,
                install_dir : instdir,
                build_by_default : true)

  # The startup code of DLLs: libentry.obj (16-bit), dllcrt0.o (32-bit).
  if host_machine.cpu_family() == 'i8086'
    custom_target('libentry' + target,
                  input : 'libentry.S',
                  output : 'libentry.obj',
                  command : cc.cmd_array() + target_c_args + c_args +
                            ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                  install : really_install,
                  install_dir : instdir,
                  build_by_default : true)
  else
    custom_target('dllcrt0' + target,
                  input : 'dllcrt0.S',
                  output : 'dllcrt0.o',
                  command : cc.cmd_array() + target_c_args + c_args +
                            ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                  install : really_install,
                  install_dir : instdir,
                  build_by_default : true)
  endif
endforeach
