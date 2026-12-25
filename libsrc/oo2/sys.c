/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C2: the native library's system layer on the OO-2, for an image the
** ROM monitor calls (plans/c2-oo2.md, answer 1): the console is the ROM's,
** BIOS_PUTC and BIOS_GETC (bios.s); there are no files, no clock and no
** arguments. See ../sys/oocc_sys.h, whose calls these are.
*/

#include <errno.h>
#include "oocc_sys.h"

/* The ROM's console calls (bios.s): a byte to COM1 and the screen; a key */
void _oo2_putc (int c);
int _oo2_getc (void);



/* stdout and stderr to the console, a line's end as CR LF; stdin from it
** raw: a key at a time, not echoed, no line editing, Return as '\n', and no
** end of file (a read waits for a key). A console is OODOS's (CON_IN); an
** image the monitor calls is a test vehicle (plans/c2-oo2.md, review F3).
*/
int _oocc_write (int fd, const char* buf, unsigned n)
{
    unsigned i;
    if (fd != 1 && fd != 2) {
        errno = EBADF;
        return -1;
    }
    for (i = 0; i < n; ++i) {
        if (buf[i] == '\n') {
            _oo2_putc ('\r');
        }
        _oo2_putc ((unsigned char) buf[i]);
    }
    return (int) n;
}

int _oocc_read (int fd, char* buf, unsigned n)
{
    int c;
    if (fd != 0) {
        errno = EBADF;
        return -1;
    }
    if (n == 0) {
        return 0;
    }
    c = _oo2_getc ();
    buf[0] = (char) (c == '\r'? '\n' : c);
    return 1;
}

/* No files: the monitor's OO-2 has none (OODOS's come with .816 programs),
** so a file's fd is never one (oocc#177's calls are for a file's)
*/
long _oocc_writel (int fd, const char* buf, unsigned n)
{
    (void) fd;
    (void) buf;
    (void) n;
    errno = EBADF;
    return -1;
}

long _oocc_readl (int fd, char* buf, unsigned n)
{
    (void) fd;
    (void) buf;
    (void) n;
    errno = EBADF;
    return -1;
}

int _oocc_open (const char* name, unsigned mode)
{
    (void) name;
    (void) mode;
    errno = ENOSYS;
    return -1;
}

int _oocc_close (int fd)
{
    if (fd < 0 || fd > 2) {
        errno = EBADF;
        return -1;
    }
    return 0;
}

long _oocc_seek (int fd, long offset, int whence)
{
    (void) offset;
    (void) whence;
    errno = (fd >= 0 && fd <= 2)? ESPIPE : EBADF;
    return -1;
}

int _oocc_remove (const char* name)
{
    (void) name;
    errno = ENOSYS;
    return -1;
}

int _oocc_rename (const char* oldname, const char* newname)
{
    (void) oldname;
    (void) newname;
    errno = ENOSYS;
    return -1;
}

/* No clock the monitor offers */
long _oocc_time (void)
{
    errno = ENOSYS;
    return -1;
}

/* No arguments: crt0 gives main argc 0 */
int _oocc_args (void)
{
    return 0;
}
