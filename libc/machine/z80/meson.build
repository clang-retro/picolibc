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

# The Z80, the 8080 and the SM83 (clang's z80, i8080 and sm83 targets).
srcs_machine = [
  'setjmp.S',
]

# The compiler calls the integer (__i_) and long long (__l_) printf and
# scanf entry points when a format string needs no more. The CP/M-80 layer
# adds them; other builds (such as the Game Boy) get them here.
if not get_option('os-cpm80')
  foreach func : ['printf', 'fprintf', 'sprintf', 'snprintf', 'asprintf',
                  'scanf', 'fscanf', 'sscanf']
    foreach variant : ['i', 'l']
      srcs_machine += '..' / '..' / '..' / 'libos' / 'msdos' / 'iovariant' / func + variant + '.c'
    endforeach
  endforeach
endif

foreach params : lib_variants
  target = params['name']
  target_dir = params['dir']
  target_c_args = params['c_args']
  set_variable('lib_machine' + target,
	       static_library('machine' + target,
			      srcs_machine,
			      pic: params['pic'],
			      include_directories: inc,
			      c_args: target_c_args + c_args + arg_fnobuiltin))
endforeach

subdir('sys')
