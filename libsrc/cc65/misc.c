/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the rest of cc65's library beyond C that the native library gives (plans/c1e-libc.md, answer 6):
** isascii(), cc65.h's mul20() and mul40(), arpa/inet.h's byte swaps, and unistd.h's close() and unlink() over
** the system layer.
*/
#include <ctype.h>
#include <arpa/inet.h>
#include "oocc_sys.h"

int isascii (int c)
{
    return (unsigned) c < 128;
}

unsigned int mul20 (unsigned char value)
{
    return value * 20u;
}

unsigned int mul40 (unsigned char value)
{
    return value * 40u;
}

int ntohs (int val)
{
    return (int) (((unsigned) val << 8) | ((unsigned) val >> 8));
}

int htons (int val)
{
    return ntohs (val);
}

long ntohl (long val)
{
    unsigned long v = (unsigned long) val;
    return (long) ((v << 24) | ((v & 0xFF00UL) << 8) | ((v >> 8) & 0xFF00UL) | (v >> 24));
}

long htonl (long val)
{
    return ntohl (val);
}

int close (int fd)
{
    return _oocc_close (fd);
}

int unlink (const char* name)
{
    return _oocc_remove (name);
}
