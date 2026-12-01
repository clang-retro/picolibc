/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright © 2026 clang-retro contributors
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above
 *    copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided
 *    with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
 * OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * The CP/M programming interface: the BDOS functions, their data
 * structures and the BIOS, for CP/M-86 (i8086-unknown-cpm) and CP/M-80
 * (z80-unknown-cpm and i8080-unknown-cpm). The names follow the Digital
 * Research programmer's guides for CP/M 2.2, CP/M-86 1.1 and CP/M 3.
 */

#ifndef _CPM_H_
#define _CPM_H_

#include <sys/cdefs.h>
#include <stdint.h>

_BEGIN_STD_C

/* Call the BDOS: on CP/M-86 INT E0h with function fn in CL and the
 * parameter in DX, an offset in DS for addresses, returning AX; on CP/M-80
 * CALL 0005h with fn in C and the parameter in DE, returning BA. Byte
 * results are in the low byte. As bdos() in BDS C, Aztec C and other CP/M
 * compilers. */
unsigned        bdos(int __fn, unsigned __dx);

/* Call the BDOS and return a full address: ES:BX on CP/M-86, with the
 * segment in the high 16 bits, and HL on CP/M-80. Use it for the
 * functions that return an address in another segment on CP/M-86:
 * BDOS_ALLOC_ADDR (27), BDOS_DPB_ADDR (31) and BDOS_GET_DMA (52). */
uint32_t        bdos_es(int __fn, unsigned __dx);

/* Copy n bytes from a full address that bdos_es() returned to near
 * memory. On CP/M-80 this is memcpy. */
void           *cpm_farcopy(void *__dst, uint32_t __src, unsigned __n);

/* The segment and the offset of a full address from bdos_es(). */
#define CPM_SEG(a) ((uint16_t)((uint32_t)(a) >> 16))
#define CPM_OFF(a) ((uint16_t)(a))

/* The BDOS functions. The systems are given for the functions that are not
 * in CP/M 2.2: "86" is CP/M-86 1.1 and CP/M-86 Plus, "3" is CP/M 3 and
 * CP/M-86 Plus. */
#define BDOS_RESET         0   /* System Reset */
#define BDOS_CONIN         1   /* Console Input */
#define BDOS_CONOUT        2   /* Console Output */
#define BDOS_AUXIN         3   /* Reader (Auxiliary) Input */
#define BDOS_AUXOUT        4   /* Punch (Auxiliary) Output */
#define BDOS_LSTOUT        5   /* List Output */
#define BDOS_CONIO         6   /* Direct Console I/O */
#define BDOS_GET_IOBYTE    7   /* Get I/O Byte (2.2, 86) */
#define BDOS_AUXIN_STATUS  7   /* Auxiliary Input Status (3) */
#define BDOS_SET_IOBYTE    8   /* Set I/O Byte (2.2, 86) */
#define BDOS_AUXOUT_STATUS 8   /* Auxiliary Output Status (3) */
#define BDOS_PRINT         9   /* Print String, ended by the delimiter */
#define BDOS_READLINE      10  /* Read Console Buffer */
#define BDOS_CONST         11  /* Get Console Status */
#define BDOS_VERSION       12  /* Return Version Number */
#define BDOS_RESET_DISKS   13  /* Reset Disk System */
#define BDOS_SELECT_DISK   14  /* Select Disk */
#define BDOS_OPEN          15  /* Open File */
#define BDOS_CLOSE         16  /* Close File */
#define BDOS_SEARCH_FIRST  17  /* Search for First */
#define BDOS_SEARCH_NEXT   18  /* Search for Next */
#define BDOS_DELETE        19  /* Delete File */
#define BDOS_READ_SEQ      20  /* Read Sequential */
#define BDOS_WRITE_SEQ     21  /* Write Sequential */
#define BDOS_MAKE          22  /* Make File */
#define BDOS_RENAME        23  /* Rename File */
#define BDOS_LOGIN_VECTOR  24  /* Return Login Vector */
#define BDOS_GET_DISK      25  /* Return Current Disk */
#define BDOS_SET_DMA       26  /* Set DMA Address (the offset on CP/M-86) */
#define BDOS_ALLOC_ADDR    27  /* Get Allocation Vector Address: bdos_es() */
#define BDOS_WRITE_PROTECT 28  /* Write Protect Disk */
#define BDOS_RO_VECTOR     29  /* Get Read-Only Vector */
#define BDOS_SET_ATTR      30  /* Set File Attributes */
#define BDOS_DPB_ADDR      31  /* Get DPB Address: bdos_es() */
#define BDOS_USER          32  /* Set/Get User Code (FFh gets) */
#define BDOS_READ_RANDOM   33  /* Read Random */
#define BDOS_WRITE_RANDOM  34  /* Write Random */
#define BDOS_FILE_SIZE     35  /* Compute File Size */
#define BDOS_SET_RANDOM    36  /* Set Random Record */
#define BDOS_RESET_DRIVE   37  /* Reset Drive */
#define BDOS_WRITE_ZERO    40  /* Write Random with Zero Fill */
#define BDOS_TEST_WRITE    41  /* Test and Write Record (3) */
#define BDOS_LOCK_RECORD   42  /* Lock Record (3) */
#define BDOS_UNLOCK_RECORD 43  /* Unlock Record (3) */
#define BDOS_MULTI_SECTOR  44  /* Set Multi-Sector Count (3) */
#define BDOS_ERROR_MODE    45  /* Set BDOS Error Mode (3) */
#define BDOS_FREE_SPACE    46  /* Get Disk Free Space (3) */
#define BDOS_CHAIN         47  /* Chain to Program (3) */
#define BDOS_FLUSH         48  /* Flush Buffers (3) */
#define BDOS_SCB           49  /* Get/Set System Control Block (3) */
#define BDOS_BIOS          50  /* Direct BIOS Call (86, 3): use bios() */
#define BDOS_SET_DMA_SEG   51  /* Set DMA Segment Base (86) */
#define BDOS_GET_DMA       52  /* Get DMA Segment Base (86): bdos_es() */
#define BDOS_MAX_MEM       53  /* Get Maximum Memory (86) */
#define BDOS_ABS_MAX_MEM   54  /* Get Absolute Maximum Memory (86) */
#define BDOS_ALLOC_MEM     55  /* Allocate Memory (86) */
#define BDOS_ALLOC_ABS_MEM 56  /* Allocate Absolute Memory (86) */
#define BDOS_FREE_MEM      57  /* Free Memory (86) */
#define BDOS_FREE_ALL_MEM  58  /* Free All Memory (86) */
#define BDOS_PROGRAM_LOAD  59  /* Program Load (86) */
#define BDOS_LOAD_OVERLAY  59  /* Load Overlay (3) */
#define BDOS_RSX           60  /* Call Resident System Extension (3) */
#define BDOS_FREE_BLOCKS   98  /* Free Blocks (3) */
#define BDOS_TRUNCATE      99  /* Truncate File (3) */
#define BDOS_SET_LABEL     100 /* Set Directory Label (3) */
#define BDOS_GET_LABEL     101 /* Return Directory Label Data (3) */
#define BDOS_READ_XFCB     102 /* Read File Date Stamps and Password Mode (3) */
#define BDOS_WRITE_XFCB    103 /* Write File XFCB (3) */
#define BDOS_SET_DATE_TIME 104 /* Set Date and Time (3) */
#define BDOS_DATE_TIME     105 /* Get Date and Time (3) */
#define BDOS_GET_DATE_TIME 105
#define BDOS_SET_PASSWORD  106 /* Set Default Password (3) */
#define BDOS_SERIAL        107 /* Return Serial Number (3) */
#define BDOS_RETURN_CODE   108 /* Get/Set Program Return Code (3) */
#define BDOS_CONSOLE_MODE  109 /* Get/Set Console Mode (3) */
#define BDOS_DELIMITER     110 /* Get/Set Output Delimiter (3) */
#define BDOS_PRINT_BLOCK   111 /* Print Block (3) */
#define BDOS_LIST_BLOCK    112 /* List Block (3) */
#define BDOS_PARSE         152 /* Parse Filename (3) */

/* Addresses in the base page. */
#define CPM_FCB1   0x5c /* the first default FCB */
#define CPM_FCB2   0x6c /* the second default FCB */
#define CPM_BUFF   0x80 /* the default DMA buffer and the command tail */

#define CPM_RECORD 128 /* bytes in a record */

/* A file control block (FCB): 33 bytes for sequential access, 36 with the
 * random record number. */
struct cpm_fcb {
    uint8_t dr;      /* drive: 0 the default, 1 A:, 2 B: ... */
    char    name[8]; /* the high bits are attributes */
    char    type[3]; /* t1 read-only, t2 system, t3 archive */
    uint8_t ex;      /* the extent */
    uint8_t s1, s2;
    uint8_t rc;    /* the records in the extent */
    uint8_t d[16]; /* the allocation map */
    uint8_t cr;    /* the current record */
    uint8_t r[3];  /* the random record: r[0] low, r[2] overflow */
} __attribute__((packed));

/* A directory entry, as Search for First and Search for Next write it to
 * the DMA buffer: four of them in a record. */
struct cpm_dir {
    uint8_t user; /* the user number, or E5h for an empty entry */
    char    name[8];
    char    type[3];
    uint8_t ex, s1, s2, rc;
    uint8_t d[16];
} __attribute__((packed));

/* A disk parameter block (BDOS_DPB_ADDR). psh and phm are in CP/M 3 only. */
struct cpm_dpb {
    uint16_t spt;      /* 128-byte records per track */
    uint8_t  bsh;      /* block shift */
    uint8_t  blm;      /* block mask */
    uint8_t  exm;      /* extent mask */
    uint16_t dsm;      /* the last block number */
    uint16_t drm;      /* the last directory entry number */
    uint8_t  al0, al1; /* the directory blocks */
    uint16_t cks;      /* the size of the directory check vector */
    uint16_t off;      /* reserved tracks */
    uint8_t  psh;      /* physical record shift (3) */
    uint8_t  phm;      /* physical record mask (3) */
} __attribute__((packed));

/* The date and time (BDOS_DATE_TIME and BDOS_SET_DATE_TIME). The day is
 * counted from 1 January 1978, which is day 1. The hour and the minute are
 * BCD. Get Date and Time returns the seconds, in BCD. */
struct cpm_dat {
    uint16_t day;
    uint8_t  hour;
    uint8_t  minute;
} __attribute__((packed));

/* The parameter block of Get/Set System Control Block (BDOS_SCB). */
struct cpm_scbpb {
    uint8_t  offset; /* the offset in the SCB */
    uint8_t  set;    /* CPM_SCB_GET, CPM_SCB_SET_BYTE or CPM_SCB_SET_WORD */
    uint16_t value;
} __attribute__((packed));
#define CPM_SCB_GET      0x00
#define CPM_SCB_SET_BYTE 0xff
#define CPM_SCB_SET_WORD 0xfe

/* The parameter block of Parse Filename (BDOS_PARSE). */
struct cpm_pfcb {
    uint16_t name; /* the address of the text */
    uint16_t fcb;  /* the address of the FCB */
} __attribute__((packed));

/* The character control block of Print Block and List Block
 * (BDOS_PRINT_BLOCK and BDOS_LIST_BLOCK). */
struct cpm_ccb {
    uint16_t addr; /* the address of the characters */
    uint16_t len;  /* the number of characters */
} __attribute__((packed));

/* The parameter block of Call Resident System Extension (BDOS_RSX). */
struct cpm_rsxpb {
    uint8_t  func;
    uint8_t  nparams;
    uint16_t params[];
} __attribute__((packed));

/* A memory control block (CP/M-86: BDOS_MAX_MEM to BDOS_FREE_ALL_MEM).
 * The base and the length are in paragraphs. */
struct cpm_mcb {
    uint16_t base;
    uint16_t length;
    uint8_t  ext;
} __attribute__((packed));

/* The BIOS. bios() calls a BIOS entry point with BC (CX) and DE (DX) and
 * returns A (AL on CP/M-86, as AX); biosh() returns HL (BX on CP/M-86), for
 * BIOS_SELDSK and BIOS_SECTRAN. On CP/M 2.2 they call the BIOS jump
 * vector; on CP/M 3, CP/M-86 1.1 and CP/M-86 Plus they use BDOS function
 * 50. The entry point numbers are not the same on CP/M-86 and CP/M-80. */
unsigned bios(int __fn, unsigned __bc, unsigned __de);
unsigned biosh(int __fn, unsigned __bc, unsigned __de);

#define BIOS_BOOT    0  /* Cold start (INIT on CP/M-86) */
#define BIOS_WBOOT   1  /* Warm start */
#define BIOS_CONST   2  /* Console status */
#define BIOS_CONIN   3  /* Console input */
#define BIOS_CONOUT  4  /* Console output */
#define BIOS_LIST    5  /* List output */
#define BIOS_PUNCH   6  /* Punch (auxiliary) output */
#define BIOS_READER  7  /* Reader (auxiliary) input */
#define BIOS_HOME    8  /* Move to track 0 */
#define BIOS_SELDSK  9  /* Select disk: biosh() */
#define BIOS_SETTRK  10 /* Set track */
#define BIOS_SETSEC  11 /* Set sector */
#define BIOS_SETDMA  12 /* Set DMA address */
#define BIOS_READ    13 /* Read sector */
#define BIOS_WRITE   14 /* Write sector */
#define BIOS_LISTST  15 /* List status */
#define BIOS_SECTRAN 16 /* Translate sector: biosh() */
#ifdef __CPM86__
#define BIOS_SETDMAB 17 /* Set DMA segment base */
#define BIOS_GETSEGB 18 /* Get memory segment table */
#define BIOS_GETIOB  19 /* Get I/O byte */
#define BIOS_SETIOB  20 /* Set I/O byte */

/* The descriptor of a direct BIOS call (BDOS_BIOS on CP/M-86). */
struct cpm_biosd {
    uint8_t  func;
    uint16_t cx;
    uint16_t dx;
} __attribute__((packed));
#else
#define BIOS_CONOST 17 /* Console output status (3) */
#define BIOS_AUXIST 18 /* Auxiliary input status (3) */
#define BIOS_AUXOST 19 /* Auxiliary output status (3) */
#define BIOS_DEVTBL 20 /* Character device table address (3) */
#define BIOS_DEVINI 21 /* Initialize character device (3) */
#define BIOS_DRVTBL 22 /* Drive table address (3) */
#define BIOS_MULTIO 23 /* Set multi-sector count (3) */
#define BIOS_FLUSH  24 /* Flush buffers (3) */
#define BIOS_MOVE   25 /* Memory to memory move (3) */
#define BIOS_TIME   26 /* Time and date (3) */
#define BIOS_SELMEM 27 /* Select memory bank (3) */
#define BIOS_SETBNK 28 /* Set bank for DMA (3) */
#define BIOS_XMOVE  29 /* Set banks for MOVE (3) */
#define BIOS_USERF  30 /* OEM function (3) */

/* The parameter block of a direct BIOS call (BDOS_BIOS on CP/M 3). */
struct cpm_biospb {
    uint8_t  func;
    uint8_t  a;
    uint16_t bc;
    uint16_t de;
    uint16_t hl;
} __attribute__((packed));
#endif

/* The BDOS version (function 12): 0022h for CP/M-86 1.x and CP/M 2.2,
 * 1031h for CP/M-86 Plus, 0031h for CP/M 3, 1431h for Concurrent CP/M. */
extern uint16_t __cpm_version;
#define _cpm_version __cpm_version

/* The base page: the group addresses, the default FCBs at 5Ch and 6Ch and
 * the command tail at 80h. */
extern uint8_t __cpm_base_page[256] __asm__("___cpm_base_page");
#define _cpm_base_page __cpm_base_page

/* Console I/O without line editing or echo, with BDOS function 6. */
int getch(void);  /* a key, waiting for it */
int getche(void); /* a key, echoed */
int kbhit(void);  /* whether a key is waiting */
int ungetch(int __c);
int putch(int __c);
int cputs(const char *__s);

_END_STD_C

#endif /* _CPM_H_ */
