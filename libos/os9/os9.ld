/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Linker script for OS-9/68K and CD-RTOS (Philips CD-i) programs.
 *
 * An OS-9 program is a memory module: a header, the code and the
 * constants. Each process that runs it gets its own data area, which the
 * code reaches through a6. So the program has two address spaces. The
 * module is linked at 0x10000000, with 0x48 bytes for the header that
 * llvm-elf2os9 writes; the code must be position-independent, so the
 * address is never used at run time. The data area is linked at 0, so the
 * address of a variable is its offset in the data area. llvm-elf2os9 puts
 * the initialized data and the list of the addresses in it into the
 * module, for the kernel to copy and relocate.
 */

ENTRY(_start)

/* The link addresses of the module and of the data area. libunwind takes
   their run-time addresses to relocate the unwind tables. */
PROVIDE_HIDDEN (__os9_module_base = 0x10000000);
PROVIDE_HIDDEN (__os9_data_base = 0);

SECTIONS
{
	. = 0x10000000 + 0x48;

	.text : {
		KEEP (*(.text.startup))
		*(.text.unlikely .text.unlikely.*)
		*(.text .text.*)
	}

	/* Constants without addresses in them, which the code reaches
	   PC-relative. */
	.rodata : ALIGN(2) {
		*(.rodata .rodata.*)
		*(.srodata .srodata.*)
	}

	/* The unwind tables of C++ exceptions. They hold link addresses
	   (the linker writes no relocations for them), and libunwind moves
	   each pointer that it reads to its run-time address. So they need
	   no relocation and stay in the module, out of the 64K data area.
	   libunwind finds them through these symbols. */
	.eh_frame : ALIGN(4) {
		PROVIDE_HIDDEN (__eh_frame_start = .);
		KEEP (*(.eh_frame))
		PROVIDE_HIDDEN (__eh_frame_end = .);
		/* No index (--eh-frame-hdr): libunwind scans the section. */
		PROVIDE_HIDDEN (__eh_frame_hdr_start = .);
		PROVIDE_HIDDEN (__eh_frame_hdr_end = .);
		. = ALIGN(2);
	}

	/* The data area. The constructor tables hold addresses, which the
	   kernel relocates, so they are data too. */
	.data 0 : {
		*(.data .data.*)
		*(.data.rel.ro .data.rel.ro.*)
		*(.sdata .sdata.*)
		/* The arrays are aligned to 4 in the objects: align their
		   start symbols too. */
		. = ALIGN(4);
		PROVIDE_HIDDEN (__bothinit_array_start = .);
		PROVIDE_HIDDEN (__preinit_array_start = .);
		KEEP (*(.preinit_array))
		PROVIDE_HIDDEN (__preinit_array_end = .);
		PROVIDE_HIDDEN (__init_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
		KEEP (*(.init_array .ctors))
		PROVIDE_HIDDEN (__init_array_end = .);
		PROVIDE_HIDDEN (__bothinit_array_end = .);
		. = ALIGN(4);
		PROVIDE_HIDDEN (__fini_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
		KEEP (*(.fini_array .dtors))
		PROVIDE_HIDDEN (__fini_array_end = .);
		/* The C++ exception tables hold absolute addresses of code and
		   data, which the kernel relocates, so they are data too. */
		*(.gcc_except_table .gcc_except_table.*)
		. = ALIGN(2);
	}

	.bss (NOLOAD) : ALIGN(2) {
		PROVIDE_HIDDEN (__bss_start = .);
		*(.bss .bss.*)
		*(.sbss .sbss.*)
		*(COMMON)
		. = ALIGN(2);
		PROVIDE_HIDDEN (__bss_end = .);
	}
	PROVIDE (_end = .);
}
