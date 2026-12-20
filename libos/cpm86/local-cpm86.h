
#ifndef _LOCAL_CPM86_H_
#define _LOCAL_CPM86_H_

#define _GNU_SOURCE

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include "cpm.h"

/* CP/M-86 BDOS calls (INT E0h): the function in CL, the parameter in DX
 * (an offset in DS for addresses). Returns AX (byte results in AL). */
uint16_t       __cpm_bdos(unsigned fn, uint16_t dx);

/* Call address addr with BC = bc, DE = de and A = the low byte of bc, and
 * return HL; A is put in __cpm_call_a. With addr 5 this calls the BDOS.
 * (CP/M-80) */
uint16_t       __cpm_call(uint16_t addr, uint16_t bc, uint16_t de);
extern uint8_t __cpm_call_a;

/* Call the BDOS and return ES in the high 16 bits and BX. (CP/M-86) */
uint32_t       __cpm_bdos_es(unsigned fn, uint16_t dx);

/* Copy n bytes from seg:off to dst in DS. (CP/M-86) */
void           __cpm_farcopy(void *dst, uint16_t off, uint16_t seg, unsigned n);

#define __CPM_PTR(p) ((uint16_t)(uintptr_t)(const void *)(p))

/* A file control block, with the random record. */
struct __cpm_fcb {
    uint8_t dr;
    char    name[8];
    char    type[3];
    uint8_t ex, s1, s2, rc;
    uint8_t d[16];
    uint8_t cr;
    uint8_t r[3];
};

/* Fill an FCB from a name such as "b:hello.txt" (any case). Returns 0, or
 * -1 with errno set for a name CP/M can't have. Wildcards (* and ?) are
 * taken when wild is set. */
int __cpm_parse_name(struct __cpm_fcb *fcb, const char *path, int wild);

/* The character devices that open() knows. */
enum {
    __CPM_DEV_NONE,
    __CPM_DEV_CON, /* CON: the console */
    __CPM_DEV_LST, /* LST: the printer */
    __CPM_DEV_PUN, /* PUN: or AUX: the punch (output) */
    __CPM_DEV_RDR, /* RDR: the reader (input) */
    __CPM_DEV_NUL, /* NUL: nothing */
};
int  __cpm_device_name(const char *path);

/* The drive of a path that names a whole drive ("B:", "B:/", "." or ""):
 * 1 to 16, 0 for the current drive, or -1 for another path. */
int  __cpm_drive_path(const char *path);
/* Write an FCB's 11-byte name as "NAME.TYP" to out (13 bytes). */
void __cpm_fcb_name(char *out, const char *name);
/* The current drive, 1 to 16. */
#define __cpm_current_drive() ((int)((uint8_t)__cpm_bdos(BDOS_GET_DISK, 0) & 15) + 1)

#define __CPM_RECORD          128

/* An open file descriptor. Files are read and written a record at a time
 * through buf, with random reads and writes. */
struct __cpm_file {
    uint8_t          flags;
    uint8_t          device;
    struct __cpm_fcb fcb;
    off_t            pos;    /* byte position */
    off_t            size;   /* bytes: the end of the file as known */
    int32_t          bufrec; /* the record in buf, or -1 */
    uint8_t          dirty;
    uint8_t          buf[__CPM_RECORD];
};

#define __CPM_FD_OPEN   0x01
#define __CPM_FD_READ   0x02
#define __CPM_FD_WRITE  0x04
#define __CPM_FD_TEXT   0x08 /* CR LF line ends, Ctrl-Z ends */
#define __CPM_FD_APPEND 0x10
#define __CPM_FD_EOF    0x20 /* a text read reached Ctrl-Z */
#define __CPM_FD_WROTE  0x40 /* written: close updates the directory */

#define __CPM_MAX_FD    16
extern struct __cpm_file *__cpm_fds[__CPM_MAX_FD];

/* The file of a descriptor, or NULL with errno EBADF. */
struct __cpm_file        *__cpm_fd(int fd);
int                       __cpm_new_fd(struct __cpm_file *f);
/* Whether stdio sees fd as a text file (see local-stdio.h). */
int                       __cpm_is_text(int fd);

/* Write out buf if it holds changes. Returns 0 or -1 (errno set). */
int                       __cpm_flush(struct __cpm_file *f);
/* Make buf hold record rec. Returns 0, 1 past the end of the file, or -1. */
int                       __cpm_load(struct __cpm_file *f, int32_t rec);

/* Console I/O for fds 0 to 2 and the devices. */
ssize_t                   __cpm_dev_read(struct __cpm_file *f, char *buf, size_t n);
ssize_t                   __cpm_dev_write(struct __cpm_file *f, const char *buf, size_t n);
void                      __cpm_conout(uint8_t device, char c);

/* The base page, at DS:0000 (crt0 reserves it). */
extern uint8_t            __cpm_base_page[256] __asm__("___cpm_base_page");

/* Heap bounds. crt0 defines __heap_start after the stack. */
extern char               __cpm_heap_start[] __asm__("___heap_start");
extern char              *__cpm_brk;
extern char              *__cpm_heap_end;

/* The BDOS version (function 12), read at startup: 0022h for CP/M-86 1.x,
 * 1031h for CP/M-86 Plus, 1431h for Concurrent CP/M. */
extern uint16_t           __cpm_version;

void                      __cpm_start(void);

#endif /* _LOCAL_CPM86_H_ */
