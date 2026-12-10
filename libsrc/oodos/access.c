/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: access() under OODOS 2.x (<unistd.h>), by stat(): F_OK, the entry is
** there; R_OK, always, if it is; W_OK, not locked (else EACCES) and on a
** volume not mounted read-only (else EROFS, by FS_VOLINFO); X_OK, a folder
** or a program, as stat()'s S_IXUSR says (else EACCES). OODOS has one user,
** so there is nothing else to check.
*/

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <oodos.h>
#include "oodos_lib.h"



static int SameName (const char* A, const char* B, unsigned N)
/* A volume's name, N bytes of A, is B, as OODOS compares them: case aside */
{
    char X, Y;

    for (; N != 0; --N, ++A, ++B) {
        X = *A;
        Y = *B;
        if (X >= 'a' && X <= 'z') {
            X -= 'a' - 'A';
        }
        if (Y >= 'a' && Y <= 'z') {
            Y -= 'a' - 'A';
        }
        if (X != Y) {
            return 0;
        }
    }
    return *B == 0;
}



static int ReadOnly (const char* Path)
/* Path is on a volume mounted read-only */
{
    struct oodos_fs_volinfo V;
    struct oodos_proc_cwd C;
    char* Cwd = 0;
    const char* Colon = strchr (Path, ':');
    int R = 0;

    if (Colon == 0) {
        /* The current volume's: PROC_CWD's path starts with its name (a path
        ** is 511 bytes at most)
        */
        if ((Cwd = malloc (512)) == 0) {
            return 0;
        }
        C.len = sizeof (C);
        C.cap = 512;
        C.buf = Cwd;
        if (oodos_callp (PROC_CWD, &C) != 0 || (Colon = strchr (Cwd, ':')) == 0) {
            free (Cwd);
            return 0;
        }
        Path = Cwd;
    }
    for (V.index = 0; ; ++V.index) {
        V.len = sizeof (V);
        if (oodos_callp (FS_VOLINFO, &V) != 0) {
            break;
        }
        if (SameName (Path, V.name, (unsigned) (Colon - Path))) {
            R = (V.flags & FSV_RDONLY) != 0;
            break;
        }
    }
    free (Cwd);
    return R;
}



int access (const char* Path, int Mode)
{
    struct stat S;

    if (stat (Path, &S) != 0) {
        return -1;
    }
    if ((Mode & W_OK) != 0) {
        if ((S.st_mode & S_IWUSR) == 0) {
            errno = EACCES;
            return -1;
        }
        if (ReadOnly (Path)) {
            errno = EROFS;
            return -1;
        }
    }
    if ((Mode & X_OK) != 0 && (S.st_mode & S_IXUSR) == 0) {
        errno = EACCES;
        return -1;
    }
    return 0;
}
