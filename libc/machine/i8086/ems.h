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
 * <ems.h>: a client of the Expanded Memory Specification (EMS, LIM 3.2
 * and 4.0). An expanded memory manager (EMM386, JemmEx, QEMM or the
 * driver of an EMS board) gives memory in 16 KiB pages. A program maps
 * logical pages of a handle into the page frame, a window below 1 MiB.
 *
 * The functions are the same for the 16-bit programs (i8086-pc-msdos, all
 * memory models) and for the 32-bit DPMI programs (i386-pc-msdos). A
 * function gives 0 when it is successful. Else it gives an error code:
 * EMS_E_NODRIVER, or the error code of the manager (0x80 to 0xFF).
 */

#ifndef _EMS_H_
#define _EMS_H_

#ifdef __cplusplus
extern "C" {
#endif

/* The handle of a set of logical pages. */
typedef unsigned short ems_handle_t;

/* The size of a page, in bytes. */
#define EMS_PAGE_SIZE 16384

/* The logical page for ems_map that unmaps a physical page (EMS 4.0). */
#define EMS_UNMAP 0xFFFF

/* The error codes. EMS_E_NODRIVER comes from this library. The other
 * codes come from the manager. */
#define EMS_E_NODRIVER       0x01 /* No expanded memory manager is installed. */
#define EMS_E_SOFTWARE       0x80 /* An internal error of the manager. */
#define EMS_E_HARDWARE       0x81 /* A hardware error. */
#define EMS_E_BUSY           0x82 /* The manager is busy. */
#define EMS_E_HANDLE         0x83 /* The handle is not valid. */
#define EMS_E_FUNCTION       0x84 /* The function is not valid. */
#define EMS_E_NOHANDLES      0x85 /* All handles are in use. */
#define EMS_E_MAP_CONTEXT    0x86 /* An error in the save or restore of the map. */
#define EMS_E_TOO_MANY_PAGES 0x87 /* The request is more than all pages. */
#define EMS_E_NOPAGES        0x88 /* The request is more than the free pages. */
#define EMS_E_ZERO_PAGES     0x89 /* The request is for 0 pages. */
#define EMS_E_LOGICAL_PAGE   0x8A /* The logical page is not in the handle. */
#define EMS_E_PHYSICAL_PAGE  0x8B /* The physical page is not valid. */
#define EMS_E_SAVE_FULL      0x8C /* The save area is full. */
#define EMS_E_ALREADY_SAVED  0x8D /* The handle already has a saved map. */
#define EMS_E_NOT_SAVED      0x8E /* The handle has no saved map. */
#define EMS_E_SUBFUNCTION    0x8F /* The subfunction is not valid. */

/* A pointer to a physical page of the page frame. It is a far pointer in
 * a 16-bit program and a flat pointer in a 32-bit program. */
#ifdef __DPMI__
typedef void *ems_ptr_t;
#else
typedef void __far *ems_ptr_t;
#endif

/* Finds the expanded memory manager. Gives 0 if a manager is installed,
 * else EMS_E_NODRIVER. The other functions call it when necessary. */
int         ems_init(void);

/* Gives the EMS version as BCD (0x40 for 4.0), or 0 if no manager is
 * installed. */
unsigned    ems_version(void);

/* Puts the real-mode segment of the page frame in *segment. */
int         ems_frame_segment(unsigned *segment);

/* Gives a pointer to physical page page (0 to 3) of the page frame, or
 * a null pointer if no manager is installed. */
ems_ptr_t   ems_frame(unsigned page);

/* Gets the number of free pages and the number of all pages. */
int         ems_query_free(unsigned *free_pages, unsigned *total_pages);

/* Allocates pages logical pages and puts the handle in *handle. EMS 3.2
 * managers do not accept 0 pages. */
int         ems_alloc(unsigned pages, ems_handle_t *handle);

/* Frees a handle and its pages. */
int         ems_free(ems_handle_t handle);

/* Maps logical page logical of handle into physical page physical of the
 * page frame. EMS_UNMAP as logical unmaps the physical page (EMS 4.0). */
int         ems_map(ems_handle_t handle, unsigned physical, unsigned logical);

/* Changes the number of logical pages of a handle (EMS 4.0). */
int         ems_realloc(ems_handle_t handle, unsigned pages);

/* Puts the number of logical pages of a handle in *pages. */
int         ems_handle_pages(ems_handle_t handle, unsigned *pages);

/* Saves the map of the page frame in the save area of handle. A
 * resident program or an interrupt handler uses it. */
int         ems_save_map(ems_handle_t handle);

/* Restores the map of the page frame from the save area of handle. */
int         ems_restore_map(ems_handle_t handle);

/* Gives a short English text for an error code. */
const char *ems_strerror(int error);

#ifdef __cplusplus
}
#endif

#endif /* _EMS_H_ */
