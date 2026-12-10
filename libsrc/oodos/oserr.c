/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): OODOS's errors as errno's (oodos's hw/future/oocc-programs.md),
** for oodos.lib's modules (sys.c's, and the POSIX functions'): a name not
** there, ENOENT; and so on; what C has no word for, EIO.
*/

#include <errno.h>
#include <oodos.h>
#include "oodos_lib.h"



int __oodos_fail (unsigned E)
{
    switch (E) {
        case E_NOTFOUND:    errno = ENOENT;     break;
        case E_EXISTS:      errno = EEXIST;     break;
        case E_NOTDIR:      errno = ENOTDIR;    break;
        case E_ISDIR:       errno = EISDIR;     break;
        case E_NOTEMPTY:    errno = ENOTEMPTY;  break;
        case E_NOSPACE:     errno = ENOSPC;     break;
        case E_WPROT:       errno = EROFS;      break;
        case E_NOMEM:       errno = ENOMEM;     break;
        case E_BADNAME:     /* fall through */
        case E_BADARG:      errno = EINVAL;     break;
        case E_BUSY:        errno = EBUSY;      break;
        case E_FULL:        errno = EMFILE;     break;
        default:            errno = EIO;        break;
    }
    return -1;
}
