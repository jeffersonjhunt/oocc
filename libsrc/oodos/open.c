/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: open() under OODOS 2.x (<fcntl.h>; oocc#174), by FS_OPEN. The
** descriptor is OODOS's handle (1-32) plus 2, as stdio numbers its own
** streams (sys.c), so read, write, lseek and close take it, and a stream's
** fileno() is one: 0 to 2 are the console.
**
** O_RDONLY, O_WRONLY and O_RDWR are OODOS's FSO_READ, FSO_WRITE and both;
** O_CREAT FSO_CREATE, and O_EXCL with it FSO_EXCL; O_TRUNC and O_APPEND
** FSO_TRUNC and FSO_APPEND, with write access (without it, OODOS refuses
** them: here they are left out). The mode argument is taken and not used:
** OODOS has no permissions. A module of its own, so a program that only
** reads and writes doesn't link these flags, and one with its own open()
** still links.
*/

#include <errno.h>
#include <fcntl.h>
#include <oodos.h>
#include "oodos_lib.h"



int open (const char* Name, int Flags, ...)
{
    struct oodos_fs_open B;
    unsigned M;
    unsigned E;

    switch (Flags & O_RDWR) {
        case O_RDONLY:  M = FSO_READ;               break;
        case O_WRONLY:  M = FSO_WRITE;              break;
        case O_RDWR:    M = FSO_READ | FSO_WRITE;   break;
        default:        errno = EINVAL;             return -1;
    }
    if (Flags & O_CREAT) {
        M |= FSO_CREATE;
        if (Flags & O_EXCL) {
            M |= FSO_EXCL;
        }
    }
    if (M & FSO_WRITE) {
        if (Flags & O_TRUNC) {
            M |= FSO_TRUNC;
        }
        if (Flags & O_APPEND) {
            M |= FSO_APPEND;
        }
    }
    B.len = sizeof (B);
    B.mode = M;
    B.path = Name;
    E = oodos_callp (FS_OPEN, &B);
    if (E != 0) {
        return __oodos_fail (E);
    }
    return (int) oodos_a + 2;
}
