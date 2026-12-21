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

# Xbox (the original Xbox, 2001) startup code and system calls on the
# kernel (xboxkrnl.exe), for i686. These go into libc itself. The program
# imports the kernel calls by ordinal through libxboxkrnl.a from
# clang-retro/xbox-sdk, which links after libc.

has_os_library = true
has_os_posix = true
has_os_fileio = true

srcs_os_xbox = [
  '_exit.c',
  'dirent.c',
  'error.c',
  'fd.c',
  'files.c',
  'lock.c',
  'lseek.c',
  'read.c',
  'sbrk.c',
  'start.c',
  'thread.c',
  'xboxtime.c',
  'write.c',
]

# The code of libos/win32 that does not call Windows: the constructors
# (__main and the .ctors list that lld makes, as on other MinGW-style
# targets), and the Microsoft C library functions that the headers
# declare for _WIN32 (_stricmp, _wcsicmp and the like).
srcs_os_xbox_win32 = [
  'ctors.c',
  'mscrt_string.c',
  'mscrt_wchar.c',
]

# Signals and sysconf come from the fallback library.
srcs_os_xbox_fallback = [
  'fpathconf.c',
  'kill.c',
  'pathconf.c',
  'raise.c',
  'signal.c',
  'sigprocmask.c',
  'sysconf.c',
]

srcs_libos += srcs_os_xbox + srcs_os_xbox_win32 + srcs_os_xbox_fallback

# C11 <threads.h>: the same declarations as on OS/2.
if really_install
  install_headers('..' / 'os2' / 'include' / 'threads.h', install_dir: include_dir)
endif

src_os_xbox = files(srcs_os_xbox)
foreach f : srcs_os_xbox_win32
  src_os_xbox += files('..' / 'win32' / f)
endforeach
foreach f : srcs_os_xbox_fallback
  src_os_xbox += files('..' / 'fallback' / f)
endforeach
