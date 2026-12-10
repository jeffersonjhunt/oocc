/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: realpath() under OODOS 2.x (<stdlib.h>): Path as a full path,
** NAME:/a/b, with "." and ".." and empty names taken out, for an entry that
** is there (FS_INFO). A path is resolved as OODOS resolves it (the OODOS 2.x
** Programmer's Guide, chapter 5, "Paths"): NAME:/x from the volume's root;
** NAME:x from the current folder if NAME is the current volume, else from its
** root; /x from the current volume's root; x from the current folder
** (PROC_CWD's, ENOENT if the program has none). ".." is taken lexically, the
** root's the root; names keep the case they are given in (OODOS compares
** them without it). Resolved must hold 512 bytes (a path is 511 at most);
** given 0, it is malloc()'s, for the caller to free.
*/

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <oodos.h>
#include "oodos_lib.h"

#define ROOM    512u            /* A path's 511 bytes at most, and its 0 */



static int Cwd (char* Out)
/* The current volume and folder into Out: 0, else -1 and errno */
{
    struct oodos_proc_cwd C;
    unsigned E;

    C.len = sizeof (C);
    C.cap = ROOM;
    C.buf = Out;
    E = oodos_callp (PROC_CWD, &C);
    return E != 0? __oodos_fail (E) : 0;
}



static int SameVolume (const char* A, unsigned N, const char* B)
/* A's first N bytes are the volume B names (B "NAME:..."), case aside */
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
    return *B == ':';
}



char* realpath (const char* Path, char* Resolved)
{
    struct oodos_fs_info I;
    const char* Colon = strchr (Path, ':');
    const char* P;
    char* Out = Resolved;
    char* Root;
    char* End;
    unsigned N;
    unsigned E;

    if (Out == 0 && (Out = malloc (ROOM)) == 0) {
        errno = ENOMEM;
        return 0;
    }

    /* Where it starts */
    if (Colon != 0) {
        N = (unsigned) (Colon - Path);
        P = Colon + 1;
        Out[0] = 0;
        if (*P != '/' && Cwd (Out) == 0 && SameVolume (Path, N, Out)) {
            /* NAME:x on the current volume: the current folder */
        } else if (N + 2 < ROOM) {
            memcpy (Out, Path, N);
            strcpy (Out + N, ":/");
        } else {
            errno = ENAMETOOLONG;
            goto Failed;
        }
    } else {
        P = Path;
        if (Cwd (Out) != 0) {
            goto Failed;
        }
        if (*P == '/') {
            strchr (Out, ':')[2] = 0;
        }
    }
    Root = strchr (Out, ':') + 2;       /* past "NAME:/" */
    End = Out + strlen (Out);

    /* Each name: "" and "." stay, ".." goes up but not past the root */
    while (*P != 0) {
        while (*P == '/') {
            ++P;
        }
        for (N = 0; P[N] != 0 && P[N] != '/'; ++N) {
        }
        if (N == 0 || (N == 1 && P[0] == '.')) {
            /* nothing */
        } else if (N == 2 && P[0] == '.' && P[1] == '.') {
            while (End > Root && End[-1] != '/') {
                --End;
            }
            if (End > Root) {
                --End;
            }
            *End = 0;
        } else {
            if ((unsigned) (End - Out) + N + 2 > ROOM) {
                errno = ENAMETOOLONG;
                goto Failed;
            }
            if (End > Root) {
                *End++ = '/';
            }
            memcpy (End, P, N);
            End += N;
            *End = 0;
        }
        P += N;
    }

    /* It must be there */
    I.len = 24;                 /* as far as its kind */
    I.handle = 0;
    I.path = Out;
    I.which = 0;
    I.reserved = 0;
    if ((E = oodos_callp (FS_INFO, &I)) != 0) {
        __oodos_fail (E);
        goto Failed;
    }
    return Out;

Failed:
    if (Resolved == 0) {
        free (Out);
    }
    return 0;
}
