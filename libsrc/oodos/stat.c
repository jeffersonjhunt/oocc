/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: stat() under OODOS 2.x (<sys/stat.h>), by FS_INFO: a file's or a
** folder's kind, size and times. st_ino is the entry's ID on its volume;
** st_mode says a folder (S_IFDIR) or a file (S_IFREG), readable, writable
** unless it is locked (FSF_LOCKED; a volume mounted read-only isn't
** looked at), and executable for a folder (it can be searched), a bundle and
** a program (a name ending .816, or the type X816, as the shell runs it).
** The times are OODOS's (to 2 seconds, local, counted as UTC as time()
** counts it, 0 for none): st_mtime the modified, st_atime the accessed,
** st_ctime the created (OODOS keeps no status-change time).
*/

#include <string.h>
#include <sys/stat.h>
#include <oodos.h>
#include "oodos_lib.h"



static int IsProgram (const char* Path, const struct oodos_fs_info* I)
/* Path names a program OODOS runs: a name ending .816, or the type X816 */
{
    size_t N = strlen (Path);
    const char* E = Path + N - 4;

    if (memcmp (I->type, "X816", 4) == 0) {
        return 1;
    }
    return N >= 4 && E[0] == '.' && E[1] == '8' && E[2] == '1' && E[3] == '6';
}



int stat (const char* Path, struct stat* Buf)
{
    struct oodos_fs_info I;
    unsigned E;

    I.len = sizeof (I);
    I.handle = 0;
    I.path = Path;
    I.which = 0;
    I.reserved = 0;
    E = oodos_callp (FS_INFO, &I);
    if (E != 0) {
        return __oodos_fail (E);
    }
    memset (Buf, 0, sizeof (*Buf));
    Buf->st_ino = I.id;
    Buf->st_nlink = 1;
    Buf->st_mode = S_IRUSR;
    if ((I.flags & FSF_LOCKED) == 0) {
        Buf->st_mode |= S_IWUSR;
    }
    if (I.kind == FSK_FOLDER) {
        Buf->st_mode |= S_IFDIR | S_IXUSR;
    } else {
        Buf->st_mode |= S_IFREG;
        if (IsProgram (Path, &I)) {
            Buf->st_mode |= S_IXUSR;
        }
        Buf->st_size = (off_t) I.length;
    }
    Buf->st_atime = (time_t) __oodos_time (I.accessed);
    Buf->st_mtime = (time_t) __oodos_time (I.modified);
    Buf->st_ctime = (time_t) __oodos_time (I.created);
    return 0;
}
