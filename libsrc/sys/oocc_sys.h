/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the native 65816 library's system layer (libsrc/sys), the
** one place the C library meets the machine. OOCLib's platform glue
** (libsrc/ooclib/platform/oocc) calls these and nothing else.
**
** Under run816 (util/run816), every call is a request through run816's
** mailbox (spec/run816-hostio.md; plans/c1e2-hostio.md): files, stdin, stdout,
** stderr, the time and the program's arguments are the host's.
**
** Each returns -1 with errno set on failure.
*/

#ifndef OOCC_SYS_H
#define OOCC_SYS_H

/* Write n bytes to fd (1 stdout, 2 stderr); the number written */
int _oocc_write (int fd, const char* buf, unsigned n);

/* Read up to n bytes from fd: the number read, 0 at the end of the file */
int _oocc_read (int fd, char* buf, unsigned n);

/* oocc#177: as _oocc_write and _oocc_read, for fwrite's and fread's large
** requests, on a file's fd (3 and up): up to 65,535 bytes in one bank, the
** count as a long (32,768 and more are negative in an int), or -1
*/
long _oocc_writel (int fd, const char* buf, unsigned n);
long _oocc_readl (int fd, char* buf, unsigned n);

/* Open a file with OOCLib's mode flags (_OOCLIB_FREAD ...): a handle */
int _oocc_open (const char* name, unsigned mode);

int _oocc_close (int fd);

/* Move fd to offset from whence (SEEK_SET ...): the new position */
long _oocc_seek (int fd, long offset, int whence);

int _oocc_remove (const char* name);
int _oocc_rename (const char* oldname, const char* newname);

/* The host's time, in seconds since 1970 */
long _oocc_time (void);
/* argv into _oocc_argbuf (pointers, then the strings): argc, or 0 if they
** don't fit; crt0.s calls it before main
*/
int _oocc_args (void);
extern char _oocc_argbuf[];

/* A request as run816's mailbox holds it, 22 bytes, no padding (cc65 adds
** none); _oocc_host (host.s) hands it over and waits for the answer
*/
struct _oocc_req {
    unsigned char   go;         /* host.s sets it last */
    unsigned char   op;
    unsigned        fd;         /* or the open mode; seek's whence in its high byte */
    unsigned char   buf[3];     /* a 24-bit address */
    unsigned char   buf2[3];
    unsigned        n;
    long            off;
    long            result;     /* -1 on failure */
    unsigned        err;        /* errno's value then */
};
long _oocc_host (struct _oocc_req* req);

/* End the program with status: crt0.s, which gives it back to run816 */
void _oocc_exit (int status);

#endif
