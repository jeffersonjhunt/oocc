/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#177: fread's and fwrite's large requests under run816 (oocc_sys.h's
** _oocc_readl and _oocc_writel): a read or a write through run816's mailbox
** (host.s; spec/run816-hostio.md), its count a long. A module of its own, so
** a program without fread or fwrite has none of it (sys.c is every
** program's).
*/

#include <errno.h>
#include "oocc_sys.h"



/* The mailbox's operations (spec/run816-hostio.md), as sys.c's */
enum { OP_WRITE = 1, OP_READ };

static struct _oocc_req Req;



static long ReadWriteL (unsigned char Op, int Fd, const char* Buf, unsigned N)
{
    long R;
#ifdef __OOCC_LARGE__
    /* The large data model's pointers are 24 bits, in any bank (spec/abi-65816.md 9.2) */
    unsigned long A = (unsigned long) Buf;
    Req.buf[0] = (unsigned char) A;
    Req.buf[1] = (unsigned char) (A >> 8);
    Req.buf[2] = (unsigned char) (A >> 16);
#else
    Req.buf[0] = (unsigned char) (unsigned) Buf;
    Req.buf[1] = (unsigned char) ((unsigned) Buf >> 8);
    Req.buf[2] = 0;                     /* C's data is in bank 0 */
#endif
    Req.op = Op;
    Req.fd = (unsigned) Fd;
    Req.n = N;
    Req.off = 0;
    R = _oocc_host (&Req);
    if (R == -1) {
        errno = Req.err;
    }
    return R;
}



long _oocc_writel (int fd, const char* buf, unsigned n)
{
    return ReadWriteL (OP_WRITE, fd, buf, n);
}



long _oocc_readl (int fd, char* buf, unsigned n)
{
    return ReadWriteL (OP_READ, fd, buf, n);
}
