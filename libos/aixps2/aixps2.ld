/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * The layout of a static AIX PS/2 program, for ld.lld. llvm-elf2coff
 * turns the ELF file into a COFF executable, with the headers (168 bytes)
 * and then the text, the data and the symbols one after another. The
 * kernel pages each section in from its offset in the file, so the text
 * starts 0xd0 bytes into a page (where AIX PS/2's ld puts it, after
 * room for the headers) and the data at 0x400000 plus where the text ends
 * in the file, modulo the 4K page. AIX PS/2's ld puts the text in page 0;
 * here it goes 64K higher (0x100d0), which leaves the low pages unmapped,
 * so a null pointer faults, and lets the program run on Linux in
 * aixps2run, which maps nothing below vm.mmap_min_addr (64K on most
 * distributions).
 */

ENTRY(_start)

SECTIONS
{
  . = 0x100d0;
  .text : {
    *(.text.unlikely .text.unlikely.*)
    *(.text .text.*)
    *(.rodata .rodata.*)
    /* libunwind finds the unwind tables of a C++ program here: the COFF
       program has no ELF header to find them with. */
    __eh_frame_start = .;
    KEEP(*(.eh_frame))
    __eh_frame_end = .;
    *(.gcc_except_table .gcc_except_table.*)
  }
  _etext = .;
  etext = .;

  . = 0x400000 + (. & 0xfff);
  .data : {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    PROVIDE_HIDDEN(__bothinit_array_start = .);
    KEEP(*(.preinit_array))
    PROVIDE_HIDDEN(__preinit_array_end = .);
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
    KEEP(*(.init_array .ctors))
    PROVIDE_HIDDEN(__init_array_end = .);
    PROVIDE_HIDDEN(__bothinit_array_end = .);
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
    KEEP(*(.fini_array .dtors))
    KEEP(*(.fini_array*))
    PROVIDE_HIDDEN(__fini_array_end = .);
    *(.data .data.*)
    *(.got .got.plt)
  }
  _edata = .;
  edata = .;
  .bss : {
    *(.bss .bss.*)
    *(COMMON)
  }
  _end = .;
  end = .;

  /DISCARD/ : { *(.note .note.*) *(.comment) }
}
