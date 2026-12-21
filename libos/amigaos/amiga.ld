/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Linker script for AmigaOS programs. llvm-elf2hunk makes one hunk of each
 * run of sections of the same kind (code, data, bss, and their chip
 * memory forms), and LoadSeg() puts each hunk at its own address. The
 * program starts at the first byte of the first hunk, so the startup code
 * comes first.
 *
 * The code hunk also holds the read-only data and the C++ exception
 * tables. The unwind tables (.eh_frame) point to the code and to the
 * language-specific data (.gcc_except_table) with PC-relative offsets,
 * because LoadSeg() can relocate only 32-bit words at even offsets. A
 * PC-relative offset can not go from one hunk to another, thus all of
 * these sections are in the code hunk.
 */

ENTRY(_start)

SECTIONS
{
	. = 0;

	.text : {
		KEEP (*(.text.startup))
		*(.text.unlikely .text.unlikely.*)
		*(.text .text.*)
		. = ALIGN(4);
		*(.rodata .rodata.*)
		*(.srodata .srodata.*)
		. = ALIGN(4);
		*(.gcc_except_table .gcc_except_table.*)
		. = ALIGN(4);
		PROVIDE_HIDDEN (__eh_frame_start = .);
		KEEP (*(.eh_frame))
		PROVIDE_HIDDEN (__eh_frame_end = .);
		/* No index (--eh-frame-hdr): libunwind scans the section. */
		PROVIDE_HIDDEN (__eh_frame_hdr_start = .);
		PROVIDE_HIDDEN (__eh_frame_hdr_end = .);
		. = ALIGN(4);
	}

	/* The data hunk. The constructor tables and the type information
	   that the exception tables point to hold addresses, which
	   LoadSeg() relocates. */
	.data : ALIGN(4) {
		*(.data .data.*)
		*(.data.rel.ro .data.rel.ro.*)
		*(.sdata .sdata.*)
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
		/* exitprocs.c keeps a pointer to __call_exitprocs here, out of
		   the destructor table: exit() calls it itself. */
		KEEP (*(.fini_array_onexit))
		. = ALIGN(4);
	}

	/* Data and code for chip memory (__chip), each in a hunk of its own
	   with the MEMF_CHIP flag. */
	.datachip : ALIGN(4) {
		*(.datachip .datachip.* .data_chip .data_chip.*)
	}

	.bss (NOLOAD) : ALIGN(4) {
		PROVIDE_HIDDEN (__bss_start = .);
		*(.bss .bss.*)
		*(.sbss .sbss.*)
		*(COMMON)
		. = ALIGN(4);
		PROVIDE_HIDDEN (__bss_end = .);
	}

	.bsschip (NOLOAD) : ALIGN(4) {
		*(.bsschip .bsschip.* .bss_chip .bss_chip.*)
	}
	PROVIDE (_end = .);
}
