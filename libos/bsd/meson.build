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

# BSD system calls, sbrk and startup code for static programs on 32-bit
# x86, x86-64, m68k, 32-bit PowerPC, 32-bit SPARC and 32-bit MIPS. The BSD is the one the compiler targets (__FreeBSD__, __NetBSD__
# or __OpenBSD__). These go into libc itself, so a program links with
# crt1.o and libc only. For OpenBSD there is also rcrt0.o, the start of a
# static position-independent program.

has_os_library = true
has_os_posix = true
has_os_fileio = true

srcs_os_bsd = [
  'bsd-file.c',
  'bsd-ipc.c',
  'bsd-mem.c',
  'bsd-proc.c',
  'bsd-sig.c',
  'bsd-time.c',
  'bsd-tty.c',
  'bsd-unix.c',
  'error.c',
  'files.c',
  'freebsd.c',
  'openbsd.c',
  'start.c',
  'stat.c',
]

# The system call code and the start code of the CPU.
bsd_cpu = {
  'x86' : 'i386',
  'x86_64' : 'x86_64',
  'm68k' : 'm68k',
  'powerpc' : 'powerpc',
  'sparc' : 'sparc',
  'mips' : 'mips',
}
if not bsd_cpu.has_key(host_machine.cpu_family())
  error('libos/bsd: no BSD support for the CPU family ' + host_machine.cpu_family())
endif
srcs_os_bsd += 'syscall-' + bsd_cpu[host_machine.cpu_family()] + '.S'
bsd_crt1 = 'crt1-' + bsd_cpu[host_machine.cpu_family()] + '.S'

# sysconf and pathconf come from the fallback library. The signals and
# the other UNIX calls are in the bsd-*.c files and in libos/unix.
srcs_os_bsd_fallback = [
  'fpathconf.c',
  'pathconf.c',
  'sysconf.c',
]

srcs_libos += srcs_os_bsd + srcs_os_bsd_fallback

src_os_bsd = files(srcs_os_bsd)
foreach f : srcs_os_bsd_fallback
  src_os_bsd += files('..' / 'fallback' / f)
endforeach

foreach params : targets
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']

  instdir = join_paths(lib_dir, target_dir)

  custom_target('crt1' + target,
                input : bsd_crt1,
                output : 'crt1.o',
                command : cc.cmd_array() + target_c_args + c_args +
                          ['-c', '@INPUT@', '-o', '@OUTPUT@'],
                install : really_install,
                install_dir : instdir,
                build_by_default : true)

  if host_machine.system() == 'openbsd'
    custom_target('rcrt0' + target,
                  input : bsd_crt1,
                  output : 'rcrt0.o',
                  command : cc.cmd_array() + target_c_args + c_args +
                            ['-DRCRT0', '-c', '@INPUT@', '-o', '@OUTPUT@'],
                  install : really_install,
                  install_dir : instdir,
                  build_by_default : true)
  endif
endforeach
