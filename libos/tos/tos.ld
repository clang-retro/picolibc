/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Linker script for Atari TOS programs. GEMDOS loads the text, data and
 * bss one after another and starts the program at the first byte of the
 * text, so: the startup code first, then the rest of the code and the
 * read-only data (the PRG text), then the constructor tables and the data
 * (the PRG data), then the bss. llvm-elf2tos turns the result into a PRG
 * file, with a fixup for each 32-bit address.
 *
 * The C++ unwind tables (.eh_frame) point to the code and to the
 * language-specific data (.gcc_except_table) with PC-relative offsets,
 * because GEMDOS can relocate only 32-bit words at even offsets. The
 * program loads as one block, so these offsets are always correct.
 */

ENTRY(_start)

SECTIONS
{
	. = 0;

	.text : {
		KEEP (*(.text.startup))
		*(.text.unlikely .text.unlikely.*)
		*(.text .text.*)
	}

	.rodata : ALIGN(2) {
		*(.rodata .rodata.*)
		*(.srodata .srodata.*)
		. = ALIGN(4);
		*(.gcc_except_table .gcc_except_table.*)
	}

	.eh_frame : ALIGN(4) {
		PROVIDE_HIDDEN (__eh_frame_start = .);
		KEEP (*(.eh_frame))
		PROVIDE_HIDDEN (__eh_frame_end = .);
		/* No index (--eh-frame-hdr): libunwind scans the section. */
		PROVIDE_HIDDEN (__eh_frame_hdr_start = .);
		PROVIDE_HIDDEN (__eh_frame_hdr_end = .);
		. = ALIGN(2);
	}

	.init_array : ALIGN(2) {
		PROVIDE_HIDDEN (__bothinit_array_start = .);
		PROVIDE_HIDDEN (__preinit_array_start = .);
		KEEP (*(.preinit_array))
		PROVIDE_HIDDEN (__preinit_array_end = .);
		PROVIDE_HIDDEN (__init_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
		KEEP (*(.init_array .ctors))
		PROVIDE_HIDDEN (__init_array_end = .);
		PROVIDE_HIDDEN (__bothinit_array_end = .);
	}

	.fini_array : ALIGN(2) {
		PROVIDE_HIDDEN (__fini_array_start = .);
		KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
		KEEP (*(.fini_array .dtors))
		PROVIDE_HIDDEN (__fini_array_end = .);
		/* exitprocs.c keeps a pointer to __call_exitprocs here, out of
		   the destructor table: exit() calls it itself. */
		KEEP (*(.fini_array_onexit))
	}

	.data : ALIGN(2) {
		*(.data .data.*)
		*(.data.rel.ro .data.rel.ro.*)
		*(.sdata .sdata.*)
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
