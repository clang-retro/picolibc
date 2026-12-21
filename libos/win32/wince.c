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
 * Windows CE has a smaller Win32 API than desktop Windows: coredll.dll has
 * only the wide (W) forms of the functions that take strings, and has no
 * consoles, no current directory, no environment and no standard handles.
 * This file has the functions of local-win32.h that coredll.dll does not
 * have, as __wince_ functions that local-win32.h puts in their place. They
 * use the wide functions with names in the ANSI code page, and keep the
 * state that Windows CE does not keep: the current directory, the standard
 * handles and the command line.
 */

#include "local-win32.h"
#include <string.h>
#include <strings.h>
#include <wchar.h>

#define MAX_PATH                   260
#define ERROR_FILENAME_EXCED_RANGE 206
#define ERROR_PATH_NOT_FOUND       3
#define ERROR_INVALID_PARAMETER    87
#define VER_PLATFORM_WIN32_CE      3

/* GetCurrentProcess() of Windows CE: SH_CURPROC plus SYS_HANDLE_BASE. */
#define WINCE_CURRENT_PROCESS ((__win32_handle)(uintptr_t)0x42)

/* The Windows CE forms of the structures, with wide names. */
struct find_data_w {
    __win32_dword           attributes;
    struct __win32_filetime creation, access, write;
    __win32_dword           size_high, size_low;
    __win32_dword           oid;
    wchar_t                 name[MAX_PATH];
};

struct os_version_info_w {
    __win32_dword size, major, minor, build, platform;
    wchar_t       service_pack[128];
};

__WIN32_API __win32_handle CreateFileW(const wchar_t *name, __win32_dword access,
                                       __win32_dword share, void *security,
                                       __win32_dword disposition, __win32_dword flags,
                                       __win32_handle template_file);
__WIN32_API __win32_bool   DeleteFileW(const wchar_t *name);
__WIN32_API __win32_bool   MoveFileW(const wchar_t *from, const wchar_t *to);
__WIN32_API __win32_bool   CreateDirectoryW(const wchar_t *name, void *security);
__WIN32_API __win32_bool   RemoveDirectoryW(const wchar_t *name);
__WIN32_API __win32_dword  GetFileAttributesW(const wchar_t *name);
__WIN32_API __win32_bool   SetFileAttributesW(const wchar_t *name, __win32_dword attributes);
__WIN32_API __win32_handle FindFirstFileW(const wchar_t *pattern, struct find_data_w *data);
__WIN32_API __win32_bool   FindNextFileW(__win32_handle h, struct find_data_w *data);
__WIN32_API __win32_handle GetModuleHandleW(const wchar_t *name);
__WIN32_API __win32_dword  GetModuleFileNameW(__win32_handle module, wchar_t *name,
                                              __win32_dword size);
__WIN32_API __win32_handle LoadLibraryW(const wchar_t *name);
__WIN32_API void          *GetProcAddressW(__win32_handle module, const wchar_t *name);
__WIN32_API __win32_bool   GetVersionExW(struct os_version_info_w *info);
__WIN32_API __win32_bool   TerminateProcess(__win32_handle process, unsigned int status);
__WIN32_API __win32_bool   GetDiskFreeSpaceExW(const wchar_t *root, uint64_t *available,
                                               uint64_t *total, uint64_t *free_bytes);
__WIN32_API __win32_bool   GetStdioPathW(__win32_dword id, wchar_t *path, __win32_dword *size);

/* The arguments of the entry point, from start.c. */
static const wchar_t      *entry_cmdline = L"";
static int                 entry_show = __WIN32_SW_SHOWDEFAULT;

/* Keeps the command line and the show state that Windows CE gives to the
 * entry point of a program. */
void
__wince_set_entry_args(const wchar_t *cmdline, int show)
{
    if (cmdline)
        entry_cmdline = cmdline;
    entry_show = show;
}

/* Converts a name in the ANSI code page to a wide name in out (MAX_PATH
 * characters). Returns 0 and sets the last error when it does not fit. */
static int
to_wide(const char *name, wchar_t *out)
{
    if (!MultiByteToWideChar(__WIN32_CP_ACP, 0, name, -1, out, MAX_PATH)) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    return 1;
}

/* Converts a wide name to the ANSI code page in out (size bytes). Returns the
 * length without the null, or 0 when it does not fit. */
static __win32_dword
to_ansi(const wchar_t *name, char *out, __win32_dword size)
{
    int n = WideCharToMultiByte(__WIN32_CP_ACP, 0, name, -1, out, (int)size, NULL, NULL);
    return n > 0 ? (__win32_dword)(n - 1) : 0;
}

/* The current directory, which Windows CE does not have. It starts as the
 * directory of the program file. */
static wchar_t cwd[MAX_PATH];

/* Sets cwd to the directory of the program file, if it is not set. */
static void
init_cwd(void)
{
    if (cwd[0])
        return;
    __win32_dword n = GetModuleFileNameW(NULL, cwd, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        cwd[0] = L'\\';
        cwd[1] = 0;
        return;
    }
    wchar_t *slash = NULL;
    for (wchar_t *p = cwd; *p; p++)
        if (*p == L'\\' || *p == L'/')
            slash = p;
    if (!slash || slash == cwd)
        cwd[1] = 0, cwd[0] = L'\\';
    else
        *slash = 0;
}

/* Tests for a device name, such as "COM1:", which has a colon. Device names
 * do not go through the current directory. */
static int
is_device(const wchar_t *name)
{
    for (; *name; name++)
        if (*name == L':')
            return 1;
    return 0;
}

/*
 * Makes the full form of a wide name in out (MAX_PATH characters): a name
 * that does not start with a separator is relative to the current
 * directory. Slashes become backslashes, and ".", ".." and repeated
 * separators are removed. Device names do not change. Returns the length,
 * or 0 with the last error set when the result does not fit.
 */
static size_t
full_path(const wchar_t *name, wchar_t *out)
{
    wchar_t tmp[2 * MAX_PATH];
    size_t  n = 0;
    if (is_device(name)) {
        size_t len = wcslen(name);
        if (len >= MAX_PATH) {
            SetLastError(ERROR_FILENAME_EXCED_RANGE);
            return 0;
        }
        memcpy(out, name, (len + 1) * sizeof(wchar_t));
        return len;
    }
    if (name[0] != L'\\' && name[0] != L'/') {
        init_cwd();
        n = wcslen(cwd);
        memcpy(tmp, cwd, n * sizeof(wchar_t));
        tmp[n++] = L'\\';
    }
    for (; *name; name++) {
        if (n >= sizeof(tmp) / sizeof(tmp[0]) - 1) {
            SetLastError(ERROR_FILENAME_EXCED_RANGE);
            return 0;
        }
        tmp[n++] = *name == L'/' ? L'\\' : *name;
    }
    tmp[n] = 0;

    /* Copy the parts to out, without "." and with ".." taking away the part
     * before it. */
    size_t o = 0;
    for (const wchar_t *p = tmp; *p;) {
        while (*p == L'\\')
            p++;
        const wchar_t *start = p;
        while (*p && *p != L'\\')
            p++;
        size_t len = (size_t)(p - start);
        if (len == 0 || (len == 1 && start[0] == L'.'))
            continue;
        if (len == 2 && start[0] == L'.' && start[1] == L'.') {
            while (o > 0 && out[o - 1] != L'\\')
                o--;
            if (o > 0)
                o--;
            continue;
        }
        if (o + 1 + len >= MAX_PATH) {
            SetLastError(ERROR_FILENAME_EXCED_RANGE);
            return 0;
        }
        out[o++] = L'\\';
        memcpy(out + o, start, len * sizeof(wchar_t));
        o += len;
    }
    if (o == 0)
        out[o++] = L'\\';
    out[o] = 0;
    return o;
}

/* Converts an ANSI name to its full wide form in out (MAX_PATH characters).
 * Returns 0 with the last error set on error. */
static int
full_wide(const char *name, wchar_t *out)
{
    wchar_t wide[MAX_PATH];
    return to_wide(name, wide) && full_path(wide, out) != 0;
}

/* CreateFileW with a name relative to the current directory. */
static __win32_handle
__wince_CreateFileW(const wchar_t *name, __win32_dword access, __win32_dword share, void *security,
                    __win32_dword disposition, __win32_dword flags, __win32_handle template_file)
{
    wchar_t full[MAX_PATH];
    if (!full_path(name, full))
        return __WIN32_INVALID_HANDLE;
    return CreateFileW(full, access, share, security, disposition, flags, template_file);
}

/* GetFileAttributesW with a name relative to the current directory. */
static __win32_dword
__wince_GetFileAttributesW(const wchar_t *name)
{
    wchar_t full[MAX_PATH];
    if (!full_path(name, full))
        return __WIN32_INVALID_FILE_ATTRIBUTES;
    return GetFileAttributesW(full);
}

/* CreateFileA: CreateFileW with the wide full name. */
__win32_handle
__wince_CreateFileA(const char *name, __win32_dword access, __win32_dword share, void *security,
                    __win32_dword disposition, __win32_dword flags, __win32_handle template_file)
{
    wchar_t full[MAX_PATH];
    if (!full_wide(name, full))
        return __WIN32_INVALID_HANDLE;
    return CreateFileW(full, access, share, security, disposition, flags, template_file);
}

/* DeleteFileA: DeleteFileW with the wide full name. */
__win32_bool
__wince_DeleteFileA(const char *name)
{
    wchar_t full[MAX_PATH];
    return full_wide(name, full) && DeleteFileW(full);
}

/* MoveFileA: MoveFileW with the wide full names. */
__win32_bool
__wince_MoveFileA(const char *from, const char *to)
{
    wchar_t full_from[MAX_PATH], full_to[MAX_PATH];
    return full_wide(from, full_from) && full_wide(to, full_to) && MoveFileW(full_from, full_to);
}

/* CreateDirectoryA: CreateDirectoryW with the wide full name. */
__win32_bool
__wince_CreateDirectoryA(const char *name, void *security)
{
    wchar_t full[MAX_PATH];
    return full_wide(name, full) && CreateDirectoryW(full, security);
}

/* RemoveDirectoryA: RemoveDirectoryW with the wide full name. */
__win32_bool
__wince_RemoveDirectoryA(const char *name)
{
    wchar_t full[MAX_PATH];
    return full_wide(name, full) && RemoveDirectoryW(full);
}

/* GetFileAttributesA: GetFileAttributesW with the wide full name. */
__win32_dword
__wince_GetFileAttributesA(const char *name)
{
    wchar_t full[MAX_PATH];
    if (!full_wide(name, full))
        return __WIN32_INVALID_FILE_ATTRIBUTES;
    return GetFileAttributesW(full);
}

/* SetFileAttributesA: SetFileAttributesW with the wide full name. */
__win32_bool
__wince_SetFileAttributesA(const char *name, __win32_dword attributes)
{
    wchar_t full[MAX_PATH];
    return full_wide(name, full) && SetFileAttributesW(full, attributes);
}

/* Copies the Windows CE find data to the ANSI form. Returns 0 when the name
 * does not fit. */
static int
to_find_data(const struct find_data_w *w, struct __win32_find_data *a)
{
    a->attributes = w->attributes;
    a->creation = w->creation;
    a->access = w->access;
    a->write = w->write;
    a->size_high = w->size_high;
    a->size_low = w->size_low;
    a->reserved0 = 0;
    a->reserved1 = 0;
    a->short_name[0] = 0;
    if (!to_ansi(w->name, a->name, sizeof(a->name)) && w->name[0]) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    return 1;
}

/* FindFirstFileA: FindFirstFileW with the wide full pattern. */
__win32_handle
__wince_FindFirstFileA(const char *pattern, struct __win32_find_data *data)
{
    wchar_t            full[MAX_PATH];
    struct find_data_w w;
    if (!full_wide(pattern, full))
        return __WIN32_INVALID_HANDLE;
    __win32_handle h = FindFirstFileW(full, &w);
    if (h == __WIN32_INVALID_HANDLE)
        return h;
    if (!to_find_data(&w, data)) {
        FindClose(h);
        return __WIN32_INVALID_HANDLE;
    }
    return h;
}

/* FindNextFileA: FindNextFileW, with the name in the ANSI code page. */
__win32_bool
__wince_FindNextFileA(__win32_handle h, struct __win32_find_data *data)
{
    struct find_data_w w;
    return FindNextFileW(h, &w) && to_find_data(&w, data);
}

/* GetFullPathNameA: the full name with the emulated current directory. */
__win32_dword
__wince_GetFullPathNameA(const char *name, __win32_dword size, char *buf, char **file_part)
{
    wchar_t full[MAX_PATH];
    char    tmp[MAX_PATH * 2];
    if (!full_wide(name, full))
        return 0;
    __win32_dword n = to_ansi(full, tmp, sizeof(tmp));
    if (n == 0) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    if (n >= size)
        return n + 1;
    memcpy(buf, tmp, n + 1);
    if (file_part) {
        char *last = strrchr(buf, '\\');
        *file_part = last && last[1] ? last + 1 : NULL;
    }
    return n;
}

/* GetCurrentDirectoryA: the emulated current directory. */
__win32_dword
__wince_GetCurrentDirectoryA(__win32_dword size, char *buf)
{
    char tmp[MAX_PATH * 2];
    init_cwd();
    __win32_dword n = to_ansi(cwd, tmp, sizeof(tmp));
    if (n == 0)
        return 0;
    if (n >= size)
        return n + 1;
    memcpy(buf, tmp, n + 1);
    return n;
}

/* Sets the emulated current directory to full, a full wide name, if it is a
 * directory that exists. Returns 0 with the last error set on error. */
static __win32_bool
set_cwd(const wchar_t *full)
{
    __win32_dword attributes = GetFileAttributesW(full);
    if (attributes == __WIN32_INVALID_FILE_ATTRIBUTES)
        return 0;
    if (!(attributes & __WIN32_FILE_ATTRIBUTE_DIR)) {
        SetLastError(ERROR_PATH_NOT_FOUND);
        return 0;
    }
    memcpy(cwd, full, sizeof(cwd));
    return 1;
}

/* SetCurrentDirectoryA: sets the emulated current directory to a directory
 * that exists. */
__win32_bool
__wince_SetCurrentDirectoryA(const char *name)
{
    wchar_t full[MAX_PATH];
    return full_wide(name, full) && set_cwd(full);
}

/* SetCurrentDirectoryW: as SetCurrentDirectoryA, with a wide name. */
__win32_bool
__wince_SetCurrentDirectoryW(const wchar_t *name)
{
    wchar_t full[MAX_PATH];
    return full_path(name, full) != 0 && set_cwd(full);
}

/* GetCurrentDirectoryW: the emulated current directory as a wide name. The
 * result is as for GetCurrentDirectoryA: the length, or the size that buf
 * must have when it is too small. */
__win32_dword
__wince_GetCurrentDirectoryW(__win32_dword size, wchar_t *buf)
{
    init_cwd();
    size_t n = wcslen(cwd);
    if (n >= size)
        return (__win32_dword)n + 1;
    memcpy(buf, cwd, (n + 1) * sizeof(wchar_t));
    return (__win32_dword)n;
}

/* The full wide name of name, with the emulated current directory, in out
 * (MAX_PATH characters). Returns its length, or 0 with the last error set. */
size_t
__wince_full_path(const wchar_t *name, wchar_t *out)
{
    return full_path(name, out);
}

/* GetDiskFreeSpaceA: the counts from GetDiskFreeSpaceExW, as clusters of one
 * 512-byte sector. */
__win32_bool
__wince_GetDiskFreeSpaceA(const char *root, __win32_dword *sectors_per_cluster,
                          __win32_dword *bytes_per_sector, __win32_dword *free_clusters,
                          __win32_dword *total_clusters)
{
    wchar_t  full[MAX_PATH];
    uint64_t available, total, free_bytes;
    if (!full_wide(root ? root : "\\", full)
        || !GetDiskFreeSpaceExW(full, &available, &total, &free_bytes))
        return 0;
    *sectors_per_cluster = 1;
    *bytes_per_sector = 512;
    *free_clusters = (__win32_dword)(available / 512 > 0xffffffffU ? 0xffffffffU : available / 512);
    *total_clusters = (__win32_dword)(total / 512 > 0xffffffffU ? 0xffffffffU : total / 512);
    return 1;
}

/* GetLogicalDrives: Windows CE has no drive letters. */
__win32_dword
__wince_GetLogicalDrives(void)
{
    return 0;
}

/* The standard handles, which SetStdHandle sets or GetStdHandle opens. */
static __win32_handle std_handles[3];
static unsigned char  std_opened;

/* The index (0 to 2) of a STD_*_HANDLE value, or -1. */
static int
std_index(__win32_dword which)
{
    if (which == __WIN32_STD_INPUT_HANDLE)
        return 0;
    if (which == __WIN32_STD_OUTPUT_HANDLE)
        return 1;
    if (which == __WIN32_STD_ERROR_HANDLE)
        return 2;
    return -1;
}

/* GetStdHandle: opens the device that GetStdioPathW gives for the standard
 * stream. Without such a device, the stream has no handle. */
__win32_handle
__wince_GetStdHandle(__win32_dword which)
{
    int i = std_index(which);
    if (i < 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return __WIN32_INVALID_HANDLE;
    }
    if (!(std_opened & (1 << i))) {
        wchar_t       path[MAX_PATH];
        __win32_dword size = sizeof(path);
        std_opened |= (unsigned char)(1 << i);
        if (GetStdioPathW((__win32_dword)i, path, &size) && path[0]) {
            __win32_handle h
                = CreateFileW(path, i == 0 ? __WIN32_GENERIC_READ : __WIN32_GENERIC_WRITE,
                              __WIN32_FILE_SHARE_READ | __WIN32_FILE_SHARE_WRITE, NULL,
                              i == 0 ? __WIN32_OPEN_EXISTING : __WIN32_OPEN_ALWAYS, 0, NULL);
            if (h != __WIN32_INVALID_HANDLE)
                std_handles[i] = h;
        }
    }
    return std_handles[i] ? std_handles[i] : __WIN32_INVALID_HANDLE;
}

/* SetStdHandle: keeps the handle for GetStdHandle. */
__win32_bool
__wince_SetStdHandle(__win32_dword which, __win32_handle h)
{
    int i = std_index(which);
    if (i < 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return 0;
    }
    std_handles[i] = h;
    std_opened |= (unsigned char)(1 << i);
    return 1;
}

/* GetFileType: a handle with file information is a disk file, and other
 * handles are devices. Windows CE has no pipes for file handles. */
__win32_dword
__wince_GetFileType(__win32_handle h)
{
    struct __win32_file_info info;
    if (GetFileInformationByHandle(h, &info))
        return __WIN32_FILE_TYPE_DISK;
    return __WIN32_FILE_TYPE_CHAR;
}

/* The function of coredll.dll with a name, or NULL when this Windows CE
 * does not have it. */
static void *
coredll_function(const wchar_t *name)
{
    __win32_handle coredll = GetModuleHandleW(L"coredll.dll");
    return coredll ? GetProcAddressW(coredll, name) : NULL;
}

typedef __win32_bool (*duplicate_handle_t)(__win32_handle, __win32_handle, __win32_handle,
                                           __win32_handle *, __win32_dword, __win32_bool,
                                           __win32_dword);

/* DuplicateHandle, when this Windows CE has it. */
__win32_bool
__wince_DuplicateHandle(__win32_handle from_process, __win32_handle h, __win32_handle to_process,
                        __win32_handle *out, __win32_dword access, __win32_bool inherit,
                        __win32_dword options)
{
    duplicate_handle_t fn = (duplicate_handle_t)coredll_function(L"DuplicateHandle");
    if (!fn) {
        SetLastError(__WIN32_ERROR_CALL_NOT_IMPLEMENTED);
        return 0;
    }
    return fn(from_process, h, to_process, out, access, inherit, options);
}

/* CreatePipe: Windows CE has no anonymous pipes. */
__win32_bool
__wince_CreatePipe(__win32_handle *read, __win32_handle *write,
                   struct __win32_security_attributes *security, __win32_dword size)
{
    (void)read;
    (void)write;
    (void)security;
    (void)size;
    SetLastError(__WIN32_ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

/* CreateProcessA: CreateProcessW with wide names. Windows CE has no
 * inherited handles and no environment, so those arguments are ignored. */
__WIN32_API __win32_bool CreateProcessW(const wchar_t *application, wchar_t *command_line,
                                        void *process_security, void *thread_security,
                                        __win32_bool inherit, __win32_dword flags, void *env,
                                        const wchar_t *directory, void *startup,
                                        struct __win32_process_info *info);

__win32_bool
__wince_CreateProcessA(const char *application, char *command_line,
                       struct __win32_security_attributes *process_security,
                       struct __win32_security_attributes *thread_security, __win32_bool inherit,
                       __win32_dword flags, void *env, const char *directory,
                       struct __win32_startup_info *startup, struct __win32_process_info *info)
{
    (void)process_security;
    (void)thread_security;
    (void)inherit;
    (void)env;
    (void)directory;
    (void)startup;
    wchar_t  app[MAX_PATH];
    wchar_t  args[1024];
    wchar_t *app_arg = NULL;
    if (application) {
        if (!full_wide(application, app))
            return 0;
        app_arg = app;
    }
    if (command_line
        && !MultiByteToWideChar(__WIN32_CP_ACP, 0, command_line, -1, args,
                                (int)(sizeof(args) / sizeof(args[0])))) {
        SetLastError(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    return CreateProcessW(app_arg, command_line ? args : NULL, NULL, NULL, 0, flags & 0xffff, NULL,
                          NULL, NULL, info);
}

/* GetModuleHandleA: GetModuleHandleW. kernel32.dll is coredll.dll, which has
 * the functions of kernel32.dll on Windows CE. */
__win32_handle
__wince_GetModuleHandleA(const char *name)
{
    wchar_t wide[MAX_PATH];
    if (!name)
        return GetModuleHandleW(NULL);
    if (!strcasecmp(name, "kernel32.dll") || !strcasecmp(name, "kernel32"))
        return GetModuleHandleW(L"coredll.dll");
    return to_wide(name, wide) ? GetModuleHandleW(wide) : NULL;
}

/* GetModuleFileNameA: GetModuleFileNameW, with the name in the ANSI code
 * page. */
__win32_dword
__wince_GetModuleFileNameA(__win32_handle module, char *name, __win32_dword size)
{
    wchar_t       wide[MAX_PATH];
    char          tmp[MAX_PATH * 2];
    __win32_dword n = GetModuleFileNameW(module, wide, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return 0;
    n = to_ansi(wide, tmp, sizeof(tmp));
    if (size == 0)
        return 0;
    if (n >= size) {
        memcpy(name, tmp, size - 1);
        name[size - 1] = 0;
        return size;
    }
    memcpy(name, tmp, n + 1);
    return n;
}

/* LoadLibraryA: LoadLibraryW. */
__win32_handle
__wince_LoadLibraryA(const char *name)
{
    wchar_t wide[MAX_PATH];
    return to_wide(name, wide) ? LoadLibraryW(wide) : NULL;
}

/* GetProcAddress: GetProcAddressW with a wide name, or with an ordinal.
 * CreateFileW and GetFileAttributesW of coredll.dll come with the current
 * directory. */
void *
__wince_GetProcAddress(__win32_handle module, const char *name)
{
    wchar_t wide[128];
    if ((uintptr_t)name < 0x10000)
        return GetProcAddressW(module, (const wchar_t *)name);
    if (module == GetModuleHandleW(L"coredll.dll")) {
        if (!strcmp(name, "CreateFileW"))
            return (void *)__wince_CreateFileW;
        if (!strcmp(name, "GetFileAttributesW"))
            return (void *)__wince_GetFileAttributesW;
    }
    if (!MultiByteToWideChar(__WIN32_CP_ACP, 0, name, -1, wide, 128))
        return NULL;
    return GetProcAddressW(module, wide);
}

/* GetVersion: the Windows CE version from GetVersionExW, in the form of
 * Windows NT (bit 31 clear). */
__win32_dword
__wince_GetVersion(void)
{
    struct os_version_info_w info;
    memset(&info, 0, sizeof(info));
    info.size = sizeof(info);
    if (!GetVersionExW(&info))
        return 5;
    return (info.major & 0xff) | ((info.minor & 0xff) << 8) | ((info.build & 0x7fff) << 16);
}

/* The command line in the ANSI code page: the quoted program name, then
 * the arguments that the entry point got. */
static char *cmdline;

/* GetCommandLineA: makes the command line from the program name and the
 * arguments of the entry point. */
char *
__wince_GetCommandLineA(void)
{
    if (cmdline)
        return cmdline;
    char   program[MAX_PATH * 2];
    size_t plen = __wince_GetModuleFileNameA(NULL, program, sizeof(program));
    int    alen = WideCharToMultiByte(__WIN32_CP_ACP, 0, entry_cmdline, -1, NULL, 0, NULL, NULL);
    if (alen < 1)
        alen = 1;
    char *buf = HeapAlloc(GetProcessHeap(), 0, plen + 3 + (size_t)alen);
    if (!buf)
        return (char *)"";
    size_t n = 0;
    buf[n++] = '"';
    memcpy(buf + n, program, plen);
    n += plen;
    buf[n++] = '"';
    buf[n++] = ' ';
    if (!WideCharToMultiByte(__WIN32_CP_ACP, 0, entry_cmdline, -1, buf + n, alen, NULL, NULL))
        buf[n] = 0;
    cmdline = buf;
    return cmdline;
}

/* GetEnvironmentStrings: Windows CE has no environment, so the block is
 * empty. */
char *
__wince_GetEnvironmentStrings(void)
{
    static char empty[2];
    return empty;
}

/* SetEnvironmentVariableA: Windows CE has no environment. The C library
 * keeps its own copy, so this does nothing. */
__win32_bool
__wince_SetEnvironmentVariableA(const char *name, const char *value)
{
    (void)name;
    (void)value;
    return 1;
}

/* GetStartupInfoA: Windows CE has no startup information but the show state
 * that the entry point got. */
void
__wince_GetStartupInfoA(struct __win32_startup_info *info)
{
    memset(info, 0, sizeof(*info));
    info->cb = sizeof(*info);
    info->flags = __WIN32_STARTF_USESHOWWINDOW;
    info->show_window = (uint16_t)entry_show;
}

/* GetCurrentProcess: the pseudo handle of the current process. */
__win32_handle
__wince_GetCurrentProcess(void)
{
    return WINCE_CURRENT_PROCESS;
}

/*
 * The kernel data page that Windows CE maps into each process. Its system
 * handle table, at SYSHANDLE_OFFSET, has the identifiers of the current
 * thread (SH_CURTHREAD) and process (SH_CURPROC). Windows CE has no
 * functions for them: its headers read the page.
 */
#ifdef __arm__
#define WINCE_USER_KDATA 0xffffc800U
#else
#define WINCE_USER_KDATA 0x00005800U
#endif
#define WINCE_SYSHANDLE_OFFSET 0x004
#define WINCE_SH_CURTHREAD     1
#define WINCE_SH_CURPROC       2

/* Reads an entry of the system handle table of the kernel data page. */
static __win32_dword
kdata_handle(int index)
{
    volatile const __win32_dword *table
        = (volatile const __win32_dword *)(uintptr_t)(WINCE_USER_KDATA + WINCE_SYSHANDLE_OFFSET);
    return table[index];
}

/* GetCurrentProcessId: from the kernel data page. */
__win32_dword
__wince_GetCurrentProcessId(void)
{
    return kdata_handle(WINCE_SH_CURPROC);
}

/* GetCurrentThreadId: from the kernel data page. */
__win32_dword
__wince_GetCurrentThreadId(void)
{
    return kdata_handle(WINCE_SH_CURTHREAD);
}

/* ExitProcess: Windows CE ends a process with TerminateProcess. */
void
__wince_ExitProcess(unsigned int status)
{
    TerminateProcess(WINCE_CURRENT_PROCESS, status);
    for (;;)
        Sleep(__WIN32_INFINITE);
}

/* LockFile: Windows CE has no byte-range locks for this C library. The lock
 * always succeeds. */
__win32_bool
__wince_LockFile(__win32_handle h, __win32_dword offset_low, __win32_dword offset_high,
                 __win32_dword n_low, __win32_dword n_high)
{
    (void)h;
    (void)offset_low;
    (void)offset_high;
    (void)n_low;
    (void)n_high;
    return 1;
}

/* UnlockFile: see LockFile. */
__win32_bool
__wince_UnlockFile(__win32_handle h, __win32_dword offset_low, __win32_dword offset_high,
                   __win32_dword n_low, __win32_dword n_high)
{
    (void)h;
    (void)offset_low;
    (void)offset_high;
    (void)n_low;
    (void)n_high;
    return 1;
}

/* Beep: Windows CE has no speaker tones. */
__win32_bool
__wince_Beep(__win32_dword frequency, __win32_dword ms)
{
    (void)frequency;
    (void)ms;
    return 1;
}

/* The console functions, which conio.c declares. */
__win32_bool __wince_GetConsoleMode(__win32_handle h, __win32_dword *mode);
__win32_bool __wince_SetConsoleMode(__win32_handle h, __win32_dword mode);
__win32_bool __wince_ReadConsoleInputA(__win32_handle h, void *buf, __win32_dword n,
                                       __win32_dword *done);
__win32_bool __wince_PeekConsoleInputA(__win32_handle h, void *buf, __win32_dword n,
                                       __win32_dword *done);
__win32_bool __wince_ReadConsoleA(__win32_handle h, void *buf, __win32_dword n, __win32_dword *done,
                                  void *reserved);
__win32_bool __wince_WriteConsoleA(__win32_handle h, const void *buf, __win32_dword n,
                                   __win32_dword *done, void *reserved);

/* GetConsoleMode: Windows CE has no console functions, so no handle is a
 * console. */
__win32_bool
__wince_GetConsoleMode(__win32_handle h, __win32_dword *mode)
{
    (void)h;
    (void)mode;
    SetLastError(__WIN32_ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

/* SetConsoleMode: see GetConsoleMode. */
__win32_bool
__wince_SetConsoleMode(__win32_handle h, __win32_dword mode)
{
    (void)h;
    (void)mode;
    SetLastError(__WIN32_ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

/* ReadConsoleInputA: see GetConsoleMode. */
__win32_bool
__wince_ReadConsoleInputA(__win32_handle h, void *buf, __win32_dword n, __win32_dword *done)
{
    (void)h;
    (void)buf;
    (void)n;
    if (done)
        *done = 0;
    SetLastError(__WIN32_ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
}

/* PeekConsoleInputA: see GetConsoleMode. */
__win32_bool
__wince_PeekConsoleInputA(__win32_handle h, void *buf, __win32_dword n, __win32_dword *done)
{
    return __wince_ReadConsoleInputA(h, buf, n, done);
}

/* ReadConsoleA: reads from the handle with ReadFile. */
__win32_bool
__wince_ReadConsoleA(__win32_handle h, void *buf, __win32_dword n, __win32_dword *done,
                     void *reserved)
{
    (void)reserved;
    return ReadFile(h, buf, n, done, NULL);
}

/* WriteConsoleA: writes to the handle with WriteFile. */
__win32_bool
__wince_WriteConsoleA(__win32_handle h, const void *buf, __win32_dword n, __win32_dword *done,
                      void *reserved)
{
    (void)reserved;
    return WriteFile(h, buf, n, done, NULL);
}
