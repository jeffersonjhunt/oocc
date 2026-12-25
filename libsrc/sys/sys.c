/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: the native 65816 library's system layer under run816: each call a
** request through run816's mailbox (host.s; spec/run816-hostio.md).
** See oocc_sys.h.
*/

#include <errno.h>
#include "oocc_sys.h"



/* The mailbox's operations (spec/run816-hostio.md) */
enum { OP_WRITE = 1, OP_READ, OP_OPEN, OP_CLOSE, OP_SEEK, OP_REMOVE, OP_RENAME, OP_TIME, OP_ARGS };

/* The arguments' room: argv's pointers, then the strings (run816 writes the
** pointers as 16 bits, the strings beside them; the large model's crt0 widens
** them)
*/
#define ARGBUF  256
char _oocc_argbuf[ARGBUF];

static struct _oocc_req Req;



static long Host (unsigned char Op, unsigned Fd, const void* Buf, const void* Buf2, unsigned N, long Off)
/* One request; on failure, errno set from run816's answer */
{
    long R;

    Req.op = Op;
    Req.fd = Fd;
#ifdef __OOCC_LARGE__
    /* The large data model's pointers are 24 bits, in any bank (spec/abi-65816.md 9.2) */
    {
        unsigned long A = (unsigned long) Buf;
        unsigned long B = (unsigned long) Buf2;
        Req.buf[0] = (unsigned char) A;
        Req.buf[1] = (unsigned char) (A >> 8);
        Req.buf[2] = (unsigned char) (A >> 16);
        Req.buf2[0] = (unsigned char) B;
        Req.buf2[1] = (unsigned char) (B >> 8);
        Req.buf2[2] = (unsigned char) (B >> 16);
    }
#else
    Req.buf[0] = (unsigned char) (unsigned) Buf;
    Req.buf[1] = (unsigned char) ((unsigned) Buf >> 8);
    Req.buf[2] = 0;                     /* C's data is in bank 0 */
    Req.buf2[0] = (unsigned char) (unsigned) Buf2;
    Req.buf2[1] = (unsigned char) ((unsigned) Buf2 >> 8);
    Req.buf2[2] = 0;
#endif
    Req.n = N;
    Req.off = Off;
    R = _oocc_host (&Req);
    if (R == -1) {
        errno = Req.err;
    }
    return R;
}



int _oocc_write (int fd, const char* buf, unsigned n)
{
    return (int) Host (OP_WRITE, fd, buf, 0, n, 0);
}



int _oocc_read (int fd, char* buf, unsigned n)
{
    return (int) Host (OP_READ, fd, buf, 0, n, 0);
}



long _oocc_writel (int fd, const char* buf, unsigned n)
{
    return Host (OP_WRITE, fd, buf, 0, n, 0);
}



long _oocc_readl (int fd, char* buf, unsigned n)
{
    return Host (OP_READ, fd, buf, 0, n, 0);
}



int _oocc_open (const char* name, unsigned mode)
{
    return (int) Host (OP_OPEN, mode, name, 0, 0, 0);
}



int _oocc_close (int fd)
{
    return (int) Host (OP_CLOSE, fd, 0, 0, 0, 0);
}



long _oocc_seek (int fd, long offset, int whence)
{
    if (fd < 0 || fd > 255 || whence < 0 || whence > 2) {
        errno = fd < 0 || fd > 255? EBADF : EINVAL;
        return -1;
    }
    return Host (OP_SEEK, ((unsigned) whence << 8) | (unsigned) fd, 0, 0, 0, offset);
}



int _oocc_remove (const char* name)
{
    return (int) Host (OP_REMOVE, 0, name, 0, 0, 0);
}



int _oocc_rename (const char* oldname, const char* newname)
{
    return (int) Host (OP_RENAME, 0, oldname, newname, 0, 0);
}



long _oocc_time (void)
{
    return Host (OP_TIME, 0, 0, 0, 0, 0);
}



int _oocc_args (void)
{
    long Argc = Host (OP_ARGS, 0, _oocc_argbuf, 0, ARGBUF, 0);
    if (Argc < 0) {
        /* They don't fit (run816 stops first; another host might not): no
        ** arguments, argv[0] a null pointer, and errno 0 as main must see it
        */
        _oocc_argbuf[0] = _oocc_argbuf[1] = 0;
        errno = 0;
        return 0;
    }
    return (int) Argc;
}
