/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: utime() under OODOS 2.x (<utime.h>), by FS_SETINFO: an entry's
** modified and accessed times, to 2 seconds (FAT's packed form, local,
** counted as UTC as time() counts it), or with no times given, now. EINVAL
** for a time before 1980 or after 2107, which OODOS can't keep.
*/

#include <errno.h>
#include <time.h>
#include <utime.h>
#include <oodos.h>
#include "oodos_lib.h"



int utime (const char* Path, const struct utimbuf* Times)
{
    struct oodos_fs_info I;
    unsigned E;

    if (Times == 0) {
        I.modified = I.accessed = __oodos_fat ((unsigned long) time (0));
    } else {
        I.modified = __oodos_fat ((unsigned long) Times->modtime);
        I.accessed = __oodos_fat ((unsigned long) Times->actime);
    }
    if (I.modified == 0 || I.accessed == 0) {
        errno = EINVAL;
        return -1;
    }
    I.len = sizeof (I);
    I.handle = 0;
    I.path = Path;
    I.which = FSW_MODIFIED | FSW_ACCESSED;
    I.reserved = 0;
    E = oodos_callp (FS_SETINFO, &I);
    return E != 0? __oodos_fail (E) : 0;
}
