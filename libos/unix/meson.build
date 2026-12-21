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

# Code for all the UNIX layers (IRIX, Solaris and BSD): threads,
# ucontext, semaphores, directories, terminals and time. The svr4-*
# files hold the system calls that IRIX and Solaris share.

srcs_os_unix = [
  'unix-aio.c',
  'unix-atomic.c',
  'unix-context.S',
  'unix-crypt.c',
  'unix-dirent.c',
  'unix-emutls.c',
  'unix-ftw.c',
  'unix-getcwd.c',
  'unix-getentropy.c',
  'unix-glob.c',
  'unix-ipc.c',
  'unix-misc.c',
  'unix-nanosleep.c',
  'unix-nls.c',
  'unix-pthread.c',
  'unix-realpath.c',
  'unix-regex.c',
  'unix-sem.c',
  'unix-signal.c',
  'unix-syslog.c',
  'unix-termios.c',
  'unix-time.c',
  'unix-timer.c',
  'unix-ucontext.c',
  'unix-wordexp.c',
  'unix-xsi.c',
]

if get_option('os-irix') or get_option('os-solaris')
  srcs_os_unix += [
    'svr4-file.c',
    'svr4-ipc.c',
    'svr4-mem.c',
    'svr4-proc.c',
    'svr4-sig.c',
    'svr4-stream.c',
    'svr4-time.c',
    'svr4-tty.c',
  ]
endif

src_os_unix = files(srcs_os_unix)

install_headers(
  'include/aio.h',
  'include/fmtmsg.h',
  'include/ftw.h',
  'include/mqueue.h',
  'include/nl_types.h',
  'include/pthread.h',
  'include/re_comp.h',
  'include/regexp.h',
  'include/semaphore.h',
  'include/stropts.h',
  'include/syslog.h',
  'include/ucontext.h',
  'include/ulimit.h',
  'include/utmpx.h',
  'include/varargs.h',
  install_dir: include_dir)

install_headers(
  'include/sys/ipc.h',
  'include/sys/msg.h',
  'include/sys/sem.h',
  'include/sys/shm.h',
  'include/sys/uio.h',
  'include/sys/utsname.h',
  install_dir: include_dir / 'sys')

# The stubs of dlopen and the others are in unix-xsi.c.
if not enable_libdl
  install_headers('../../libc/include/dlfcn.h', install_dir: include_dir)
endif
