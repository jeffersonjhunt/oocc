/*
** oocc: the native 65816 library's system layer (libsrc/native816/sys), the
** one place the C library meets the machine. PDCLib's platform glue
** (libsrc/native816/pdclib/platform/oocc) calls these and nothing else.
**
** Under run816 (util/run816) for C1(e1): output to the ACIA; no input and no
** files yet. C1(e2) serves files, stdin, stderr and the time through run816's
** mailbox (plans/c1e-libc.md, question 4), behind these same calls.
**
** Each returns -1 with errno set on failure.
*/

#ifndef OOCC_SYS_H
#define OOCC_SYS_H

/* Write n bytes to fd (1 stdout, 2 stderr); the number written */
int _oocc_write (int fd, const char* buf, unsigned n);

/* Read up to n bytes from fd: the number read, 0 at the end of the file */
int _oocc_read (int fd, char* buf, unsigned n);

/* Open a file with PDCLib's mode flags (_PDCLIB_FREAD ...): a handle */
int _oocc_open (const char* name, unsigned mode);

int _oocc_close (int fd);

/* Move fd to offset from whence (SEEK_SET ...): the new position */
long _oocc_seek (int fd, long offset, int whence);

int _oocc_remove (const char* name);
int _oocc_rename (const char* oldname, const char* newname);

/* End the program with status: crt0.s, which gives it back to run816 */
void _oocc_exit (int status);

#endif
