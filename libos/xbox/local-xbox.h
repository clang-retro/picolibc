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

#ifndef _LOCAL_XBOX_H_
#define _LOCAL_XBOX_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/*
 * The Xbox kernel (xboxkrnl.exe) calls that this layer makes. The program
 * imports them by ordinal through libxboxkrnl.a from clang-retro/xbox-sdk,
 * which the xbox.cfg config file links after libc.a. Object names are
 * 8-bit strings (OBJECT_STRING) on the Xbox, and the calls have no process
 * handles.
 */

#define __XBOX_API   __attribute__((__dllimport__, __stdcall__))
#define __XBOX_CDECL __attribute__((__dllimport__))

typedef long          __xbox_status;
typedef void         *__xbox_handle;
typedef unsigned long __xbox_ulong;

struct __xbox_string {
    unsigned short length;
    unsigned short maximum_length;
    char          *buffer;
};

struct __xbox_object_attributes {
    __xbox_handle         root_directory;
    struct __xbox_string *object_name;
    __xbox_ulong          attributes;
};

struct __xbox_io_status {
    __xbox_status status;
    __xbox_ulong  information;
};

/* FILE_BASIC_INFORMATION and the other information records the layer
 * uses, with the NT layouts. */
struct __xbox_network_open_info {
    int64_t      creation_time;
    int64_t      last_access_time;
    int64_t      last_write_time;
    int64_t      change_time;
    int64_t      allocation_size;
    int64_t      end_of_file;
    __xbox_ulong file_attributes;
};

struct __xbox_basic_info {
    int64_t      creation_time;
    int64_t      last_access_time;
    int64_t      last_write_time;
    int64_t      change_time;
    __xbox_ulong file_attributes;
};

struct __xbox_rename_info {
    unsigned char        replace_if_exists;
    __xbox_handle        root_directory;
    struct __xbox_string file_name;
};

/* FILE_FS_SIZE_INFORMATION: the size of a volume. */
struct __xbox_fs_size_info {
    int64_t      total_units;
    int64_t      available_units;
    __xbox_ulong sectors_per_unit;
    __xbox_ulong bytes_per_sector;
};

/* FILE_DIRECTORY_INFORMATION: one entry of NtQueryDirectoryFile. The
 * name is ANSI and has no terminating NUL. */
struct __xbox_dir_info {
    __xbox_ulong next_entry_offset;
    __xbox_ulong file_index;
    int64_t      creation_time, last_access_time, last_write_time, change_time;
    int64_t      end_of_file, allocation_size;
    __xbox_ulong attributes;
    __xbox_ulong name_length;
    char         name[1];
};

struct __xbox_mm_statistics {
    __xbox_ulong length;
    __xbox_ulong total_physical_pages;
    __xbox_ulong available_pages;
    __xbox_ulong virtual_memory_bytes_committed;
    __xbox_ulong virtual_memory_bytes_reserved;
    __xbox_ulong cache_pages_committed;
    __xbox_ulong pool_pages_committed;
    __xbox_ulong stack_pages_committed;
    __xbox_ulong image_pages_committed;
};

typedef void(__attribute__((__stdcall__)) * __xbox_start_routine)(void *context);
typedef void(__attribute__((__stdcall__)) * __xbox_system_routine)(__xbox_start_routine start,
                                                                   void                *context);

/* Ordinal 8. */
__XBOX_CDECL __xbox_ulong DbgPrint(const char *format, ...);
/* Ordinal 49. */
__XBOX_API void           HalReturnToFirmware(int routine);
/* Ordinal 67. */
__XBOX_API __xbox_status  IoCreateSymbolicLink(struct __xbox_string *link,
                                               struct __xbox_string *device);
/* Ordinal 69. */
__XBOX_API __xbox_status  IoDeleteSymbolicLink(struct __xbox_string *link);
/* Ordinal 99. */
__XBOX_API __xbox_status  KeDelayExecutionThread(char mode, unsigned char alertable,
                                                 int64_t *interval);
/* Ordinal 104. */
__XBOX_API void          *KeGetCurrentThread(void);
/* Ordinal 126. */
__XBOX_API uint64_t       KeQueryPerformanceCounter(void);
/* Ordinal 127. */
__XBOX_API uint64_t       KeQueryPerformanceFrequency(void);
/* Ordinal 128. */
__XBOX_API void           KeQuerySystemTime(int64_t *time);
/* Ordinal 181. */
__XBOX_API __xbox_status  MmQueryStatistics(struct __xbox_mm_statistics *stats);
/* Ordinal 184. */
__XBOX_API __xbox_status  NtAllocateVirtualMemory(void **base, __xbox_ulong zero_bits, size_t *size,
                                                  __xbox_ulong type, __xbox_ulong protect);
/* Ordinal 187. */
__XBOX_API __xbox_status  NtClose(__xbox_handle handle);
/* Ordinal 190. */
__XBOX_API __xbox_status  NtCreateFile(__xbox_handle *handle, __xbox_ulong access,
                                       struct __xbox_object_attributes *attributes,
                                       struct __xbox_io_status *iosb, int64_t *allocation_size,
                                       __xbox_ulong file_attributes, __xbox_ulong share,
                                       __xbox_ulong disposition, __xbox_ulong options);
/* Ordinal 189. type: 0 notification, 1 synchronization (auto-reset). */
__XBOX_API __xbox_status  NtCreateEvent(__xbox_handle                   *handle,
                                        struct __xbox_object_attributes *attributes, int type,
                                        unsigned char initial_state);
/* Ordinal 192. */
__XBOX_API __xbox_status  NtCreateMutant(__xbox_handle                   *handle,
                                         struct __xbox_object_attributes *attributes,
                                         unsigned char                    initial_owner);
/* Ordinal 195. */
__XBOX_API __xbox_status  NtDeleteFile(struct __xbox_object_attributes *attributes);
/* Ordinal 199. */
__XBOX_API __xbox_status  NtFreeVirtualMemory(void **base, size_t *size, __xbox_ulong type);
/* Ordinal 210. */
__XBOX_API __xbox_status  NtQueryFullAttributesFile(struct __xbox_object_attributes *attributes,
                                                    struct __xbox_network_open_info *info);
/* Ordinal 211. */
__XBOX_API __xbox_status NtQueryInformationFile(__xbox_handle handle, struct __xbox_io_status *iosb,
                                                void *info, __xbox_ulong length, int info_class);
/* Ordinal 219. */
__XBOX_API __xbox_status NtQueryDirectoryFile(__xbox_handle handle, __xbox_handle event, void *apc,
                                              void *apc_context, struct __xbox_io_status *iosb,
                                              void *buffer, __xbox_ulong length,
                                              int information_class, struct __xbox_string *mask,
                                              int restart_scan);

__XBOX_API __xbox_status NtQueryVolumeInformationFile(__xbox_handle            handle,
                                                      struct __xbox_io_status *iosb, void *buffer,
                                                      __xbox_ulong length, int information_class);

__XBOX_API __xbox_status NtReadFile(__xbox_handle handle, __xbox_handle event, void *apc,
                                    void *apc_context, struct __xbox_io_status *iosb, void *buffer,
                                    __xbox_ulong length, int64_t *offset);
/* Ordinal 221. */
__XBOX_API __xbox_status NtReleaseMutant(__xbox_handle handle, long *previous_count);
/* Ordinal 225. */
__XBOX_API __xbox_status NtSetEvent(__xbox_handle handle, long *previous_state);
/* Ordinal 226. */
__XBOX_API __xbox_status NtSetInformationFile(__xbox_handle handle, struct __xbox_io_status *iosb,
                                              void *info, __xbox_ulong length, int info_class);
/* Ordinal 236. */
__XBOX_API __xbox_status NtWriteFile(__xbox_handle handle, __xbox_handle event, void *apc,
                                     void *apc_context, struct __xbox_io_status *iosb,
                                     const void *buffer, __xbox_ulong length, int64_t *offset);
/* Ordinal 233. timeout: NULL for no limit, or a negative relative time in
 * 100 ns units. */
__XBOX_API __xbox_status NtWaitForSingleObject(__xbox_handle handle, unsigned char alertable,
                                               int64_t *timeout);
/* Ordinal 238. */
__XBOX_API __xbox_status NtYieldExecution(void);
/* Ordinal 255. */
__XBOX_API __xbox_status PsCreateSystemThreadEx(
    __xbox_handle *thread, size_t extension_size, size_t stack_size, size_t tls_size,
    __xbox_handle *thread_id, __xbox_start_routine start, void *context, unsigned char suspended,
    unsigned char debugger_thread, __xbox_system_routine system_routine);
/* Ordinal 258. */
__XBOX_API void PsTerminateSystemThread(__xbox_status status) __attribute__((noreturn));
/* Ordinal 326. */
extern __attribute__((__dllimport__)) struct __xbox_string XeImageFileName;

/* NT status values. */
#define __XBOX_SUCCESS(s)                   ((__xbox_status)(s) >= 0)
#define __XBOX_STATUS_TIMEOUT               ((__xbox_status)0x00000102L)
#define __XBOX_STATUS_END_OF_FILE           ((__xbox_status)0xC0000011L)
#define __XBOX_STATUS_NO_MORE_FILES         ((__xbox_status)0x80000006L)
#define __XBOX_STATUS_NO_SUCH_FILE          ((__xbox_status)0xC000000FL)
#define __XBOX_STATUS_OBJECT_NAME_COLLISION ((__xbox_status)0xC0000035L)

/* Access rights, share modes, dispositions and options. */
#define __XBOX_DELETE                0x00010000UL
#define __XBOX_SYNCHRONIZE           0x00100000UL
#define __XBOX_GENERIC_READ          0x80000000UL
#define __XBOX_GENERIC_WRITE         0x40000000UL
#define __XBOX_FILE_READ_ATTRIBUTES  0x0080UL
#define __XBOX_FILE_WRITE_ATTRIBUTES 0x0100UL
#define __XBOX_FILE_LIST_DIRECTORY   0x0001UL
#define __XBOX_SHARE_ALL             0x7UL
#define __XBOX_FILE_OPEN             1
#define __XBOX_FILE_CREATE           2
#define __XBOX_FILE_OPEN_IF          3
#define __XBOX_FILE_OVERWRITE        4
#define __XBOX_FILE_OVERWRITE_IF     5
#define __XBOX_FILE_DIRECTORY_FILE   0x00000001UL
#define __XBOX_FILE_SYNC_IO          0x00000020UL
#define __XBOX_FILE_NON_DIRECTORY    0x00000040UL
#define __XBOX_FILE_BACKUP_INTENT    0x00004000UL
#define __XBOX_OBJ_CASE_INSENSITIVE  0x40UL
#define __XBOX_ATTR_READONLY         0x01UL
#define __XBOX_ATTR_DIRECTORY        0x10UL
#define __XBOX_ATTR_NORMAL           0x80UL

/* Information classes. */
#define __XBOX_FILE_DIRECTORY_INFO    1
#define __XBOX_FS_SIZE_INFO           3
#define __XBOX_FILE_BASIC_INFO        4
#define __XBOX_FILE_RENAME_INFO       10
#define __XBOX_FILE_DISPOSITION_INFO  13
#define __XBOX_FILE_POSITION_INFO     14
#define __XBOX_FILE_END_OF_FILE_INFO  20
#define __XBOX_FILE_NETWORK_OPEN_INFO 34

/* Memory. */
#define __XBOX_MEM_COMMIT     0x1000UL
#define __XBOX_MEM_RESERVE    0x2000UL
#define __XBOX_MEM_RELEASE    0x8000UL
#define __XBOX_PAGE_READWRITE 0x04UL

/* HalReturnToFirmware routines. */
#define __XBOX_QUICK_REBOOT 2

/* The XBE image header, which the kernel keeps at 0x10000. */
#define __XBOX_IMAGE_STACK_SIZE (*(volatile __xbox_ulong *)0x00010130)

/* The file descriptor table. */
#define __XBOX_MAX_FD     32

#define __XBOX_FD_OPEN    0x01
#define __XBOX_FD_CONSOLE 0x02
#define __XBOX_FD_APPEND  0x04
#define __XBOX_FD_DIR     0x08

struct __xbox_fd {
    __xbox_handle handle;
    int           flags;
};

extern struct __xbox_fd __xbox_fds[__XBOX_MAX_FD];

struct __xbox_fd       *__xbox_fd(int fd);
int                     __xbox_new_fd(__xbox_handle handle, int flags);
void                    __xbox_close_fds(void);
int                     __xbox_error(__xbox_status status);
int     __xbox_path(const char *path, char *buf, size_t size, struct __xbox_string *name);
void    __xbox_init_object(struct __xbox_object_attributes *attr, struct __xbox_string *name);
void    __xbox_init_drives(void);
int64_t __xbox_unix_seconds(int64_t nt_time, long *nsec);
void    __xbox_console_write(const char *s, size_t n);
int     __win32_is_text(int fd);

/* The system routine of the threads that the layer makes (start.c): it
 * calls the start routine, then ends the thread. */
void __attribute__((__stdcall__)) __xbox_thread_entry(__xbox_start_routine start, void *context);

/* Return the kernel mutant in *H, made on first use. 0 if it can not be
 * made (lock.c). */
__xbox_handle                     __xbox_mutex_of(__xbox_handle volatile *h);

#endif /* _LOCAL_XBOX_H_ */
