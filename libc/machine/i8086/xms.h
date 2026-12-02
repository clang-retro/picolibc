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
 * <xms.h>: a client of the eXtended Memory Specification (XMS) 2.0 and
 * 3.0. An XMS driver (HIMEM.SYS, HIMEMX, JemmEx, QEMM and others) owns
 * the memory above 1 MiB. These functions find the driver and call it.
 *
 * The functions are the same for the 16-bit programs (i8086-pc-msdos, all
 * memory models) and for the 32-bit DPMI programs (i386-pc-msdos). A
 * function gives 0 when it is successful. Else it gives an error code:
 * XMS_E_NODRIVER, or the error code of the driver (0x80 to 0xFF).
 *
 * A locked block does not move. xms_lock gives its 32-bit physical
 * address, for a device that reads memory with DMA or bus mastering.
 */

#ifndef _XMS_H_
#define _XMS_H_

#ifdef __cplusplus
extern "C" {
#endif

/* The handle of an extended memory block (EMB). */
typedef unsigned short xms_handle_t;

/* The error codes. XMS_E_NODRIVER comes from this library. The other
 * codes come from the driver. */
#define XMS_E_NODRIVER       0x01 /* No XMS driver is installed. */
#define XMS_E_NOTIMPL        0x80 /* The function is not implemented. */
#define XMS_E_VDISK          0x81 /* A VDISK device is installed. */
#define XMS_E_A20            0x82 /* An A20 error occurred. */
#define XMS_E_DRIVER         0x8E /* A general driver error occurred. */
#define XMS_E_FATAL          0x8F /* An unrecoverable driver error. */
#define XMS_E_NOHMA          0x90 /* The HMA does not exist. */
#define XMS_E_HMA_USED       0x91 /* The HMA is in use. */
#define XMS_E_HMA_SIZE       0x92 /* The request is less than /HMAMIN. */
#define XMS_E_HMA_NOT_ALLOC  0x93 /* The HMA is not allocated. */
#define XMS_E_A20_ON         0x94 /* The A20 line is still enabled. */
#define XMS_E_NOMEM          0xA0 /* All extended memory is in use. */
#define XMS_E_NOHANDLES      0xA1 /* All handles are in use. */
#define XMS_E_HANDLE         0xA2 /* The handle is not valid. */
#define XMS_E_SRC_HANDLE     0xA3 /* The source handle is not valid. */
#define XMS_E_SRC_OFFSET     0xA4 /* The source offset is not valid. */
#define XMS_E_DST_HANDLE     0xA5 /* The destination handle is not valid. */
#define XMS_E_DST_OFFSET     0xA6 /* The destination offset is not valid. */
#define XMS_E_LENGTH         0xA7 /* The length is not valid. */
#define XMS_E_OVERLAP        0xA8 /* The move has a bad overlap. */
#define XMS_E_PARITY         0xA9 /* A parity error occurred. */
#define XMS_E_NOT_LOCKED     0xAA /* The block is not locked. */
#define XMS_E_LOCKED         0xAB /* The block is locked. */
#define XMS_E_LOCK_OVERFLOW  0xAC /* The lock count is at its maximum. */
#define XMS_E_LOCK_FAILED    0xAD /* The lock failed. */
#define XMS_E_UMB_SMALLER    0xB0 /* Only a smaller UMB is available. */
#define XMS_E_NOUMB          0xB1 /* No UMB is available. */
#define XMS_E_UMB_SEGMENT    0xB2 /* The UMB segment is not valid. */

/* A move request (function 0Bh). A handle of 0 is conventional memory:
 * then the offset is a real-mode address, with the segment in the high
 * 16 bits and the offset in the low 16 bits. The length must be even. */
struct xms_move {
    unsigned long length;
    xms_handle_t  src_handle;
    unsigned long src_offset;
    xms_handle_t  dst_handle;
    unsigned long dst_offset;
} __attribute__((__packed__));

/* Finds the XMS driver. Gives 0 if a driver is installed, else
 * XMS_E_NODRIVER. The other functions call it when necessary. */
int           xms_init(void);

/* Gives the version of the XMS specification as BCD (0x0300 for 3.00),
 * or 0 if no driver is installed. */
unsigned      xms_version(void);

/* Gives the internal revision of the driver as BCD, or 0. */
unsigned      xms_driver_revision(void);

/* Gives 1 if the high memory area (HMA) exists, else 0. */
int           xms_hma_exists(void);

/* Gets the size of the largest free block and the total free memory, in
 * KiB. A 16-bit program can get at most 65535 KiB. A 32-bit program
 * uses the functions of XMS 3.0 when they are available. */
int           xms_query_free(unsigned long *largest_kb, unsigned long *total_kb);

/* Allocates an extended memory block of kb KiB and puts its handle in
 * *handle. A 16-bit program can allocate at most 65535 KiB. */
int           xms_alloc(unsigned long kb, xms_handle_t *handle);

/* Frees a block. The block must not be locked. */
int           xms_free(xms_handle_t handle);

/* Changes the size of a block to kb KiB. The block must not be locked. */
int           xms_realloc(xms_handle_t handle, unsigned long kb);

/* Locks a block and puts its 32-bit physical address in *physical. The
 * block does not move until xms_unlock. Each lock adds 1 to the lock
 * count. */
int           xms_lock(xms_handle_t handle, unsigned long *physical);

/* Unlocks a block: it subtracts 1 from the lock count. */
int           xms_unlock(xms_handle_t handle);

/* Gets the data of a block: its lock count, the number of free handles
 * and its size in KiB. A pointer can be null. */
int           xms_handle_info(xms_handle_t handle, unsigned *lock_count, unsigned *free_handles,
                              unsigned long *kb);

/* Moves memory as *move tells (function 0Bh). In a 32-bit program, the
 * conventional memory addresses are real-mode addresses, not pointers. */
int           xms_move(const struct xms_move *move);

/* Copies n bytes from src to the block, at offset bytes from its start.
 * n can be odd. */
int           xms_copy_to(xms_handle_t handle, unsigned long offset, const void *src,
                          unsigned long n);

/* Copies n bytes from the block, at offset bytes from its start, to dst.
 * n can be odd. */
int           xms_copy_from(void *dst, xms_handle_t handle, unsigned long offset,
                            unsigned long n);

/* Enables the A20 line for this program (function 05h). */
int           xms_a20_enable(void);

/* Disables the A20 line for this program (function 06h). */
int           xms_a20_disable(void);

/* Puts 1 in *enabled if the A20 line is enabled, else 0. */
int           xms_a20_query(int *enabled);

/* Allocates the high memory area. Give the number of bytes that the
 * program uses. 0xFFFF is the value for an application. */
int           xms_hma_request(unsigned bytes);

/* Frees the high memory area. */
int           xms_hma_release(void);

/* Allocates an upper memory block (UMB) of paragraphs 16-byte
 * paragraphs. Puts its segment in *segment and its size in paragraphs in
 * *size. If the function fails with XMS_E_UMB_SMALLER, *size is the size
 * of the largest free UMB. */
int           xms_umb_alloc(unsigned paragraphs, unsigned *segment, unsigned *size);

/* Frees the upper memory block at segment. */
int           xms_umb_free(unsigned segment);

/* Gives a short English text for an error code. */
const char   *xms_strerror(int error);

#ifdef __cplusplus
}
#endif

#endif /* _XMS_H_ */
