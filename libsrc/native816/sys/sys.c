/*
** oocc: the native 65816 library's system layer under run816, for C1(e1).
** See oocc_sys.h.
*/

#include <errno.h>
#include "oocc_sys.h"



/* run816's ACIA (util/run816/run816.cpp): a byte stored to its data register
** is output. A 16-bit store would also write $F001 and reset it, so the
** pointer is to char.
*/
#define ACIA_DATA       (*(volatile unsigned char*) 0xF000)



int _oocc_write (int fd, const char* buf, unsigned n)
{
    unsigned i;

    if (fd != 1 && fd != 2) {
        errno = EBADF;
        return -1;
    }
    for (i = 0; i < n; ++i) {
        ACIA_DATA = buf[i];
    }
    return n;
}



int _oocc_read (int fd, char* buf, unsigned n)
{
    (void) buf;
    (void) n;
    if (fd != 0) {
        errno = EBADF;
        return -1;
    }
    /* No input yet: stdin is at its end */
    return 0;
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
    /* stdin, stdout and stderr close; there is nothing else */
    if (fd < 0 || fd > 2) {
        errno = EBADF;
        return -1;
    }
    return 0;
}



long _oocc_seek (int fd, long offset, int whence)
{
    (void) fd;
    (void) offset;
    (void) whence;
    errno = ESPIPE;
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
