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

# IBM AIX PS/2 system calls, sbrk and startup code for static programs on
# 32-bit x86. These go into libc itself, so a program links with crt1.o
# and libc only, with the layout from aixps2.ld.

has_os_library = true
has_os_posix = true
has_os_fileio = true

srcs_os_aixps2 = [
  'error.c',
  'files.c',
  'start.c',
  'stat.c',
  'syscall-i386.S',
]

# Signals, clock_gettime, sysconf, the stacks of the threads and the file
# calls that the system has under numbers we do not know (they fail with
# ENOSYS) come from the fallback library.
srcs_os_aixps2_fallback = [
  'clock_gettime.c',
  'fchmod.c',
  'fpathconf.c',
  'ftruncate.c',
  'pathconf.c',
  'pt-stack.c',
  'raise.c',
  'readlink.c',
  'signal.c',
  'sigprocmask.c',
  'symlink.c',
  'sysconf.c',
  'truncate.c',
]

srcs_libos += srcs_os_aixps2 + srcs_os_aixps2_fallback

src_os_aixps2 = files(srcs_os_aixps2)
foreach f : srcs_os_aixps2_fallback
  src_os_aixps2 += files('..' / 'fallback' / f)
endforeach

# Atomic operations, thread-local variables, the System V calls (links,
# modes, times, directories, statfs, sleep), getcwd, realpath and the
# user-level threads, from the UNIX layer.
srcs_os_aixps2_unix = [
  'sysv386.c',
  'unix-atomic.c',
  'unix-context.S',
  'unix-dirent.c',
  'unix-emutls.c',
  'unix-getcwd.c',
  'unix-nanosleep.c',
  'unix-pthread.c',
  'unix-realpath.c',
  'unix-ucontext.c',
]
foreach f : srcs_os_aixps2_unix
  src_os_aixps2 += files('..' / 'unix' / f)
endforeach

install_headers('..' / 'unix' / 'include' / 'pthread.h',
                '..' / 'unix' / 'include' / 'ucontext.h',
                install_dir: include_dir)

foreach params : targets
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']

  instdir = join_paths(lib_dir, target_dir)

  custom_target('crt1' + target,
                input : 'crt1.S',
                output : 'crt1.o',
                command : cc.cmd_array() + target_c_args + c_args +
                          ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                install : really_install,
                install_dir : instdir,
                build_by_default : true)

  install_data('aixps2.ld', install_dir : instdir)
endforeach
