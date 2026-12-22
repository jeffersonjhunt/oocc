/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: spawnv() and spawnvp() under OODOS 2.x (<process.h>): run a program
** and wait for its end, by PROC_RUN, as cl65 runs the compiler, assembler and
** linker on systems with spawnvp(). P_WAIT is the only mode (EINVAL else).
**
** The command line is Argv[1] on, separated by spaces, as OODOS's crt0 splits
** it again (doc/oodos.md): a word with a space, or an empty one, goes in
** double quotes. Argv[0] isn't passed (OODOS gives a program its own path as
** argv[0], from OODOS 2.14, or ""). A word with a double quote can't be
** passed (EINVAL), nor a line over OODOS's 255 characters (E2BIG).
**
** spawnv runs Path as OODOS takes it: a .816 file, or a bundle. spawnvp looks
** for File as OODOS's shell does (the User's Guide, chapter 2, "Programs"): a
** name with a ':' or a '/' as it is; else in the current folder, then in
** SYSTEM:/System/Commands; in each as given, then with .816, then with .APP
** added, the first that is a program (a name ending .816 or the type X816,
** or a folder that is a bundle).
**
** The result is the program's exit code. -1 and errno if it didn't start
** (ENOENT, ENOEXEC for a file OODOS won't run, ENOMEM ...), or ended by
** Break (EINTR) or a fault (EFAULT).
*/

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <process.h>
#include <oodos.h>
#include "oodos_lib.h"

#define ARGMAX  255u            /* PROC_ARGMAX */
#define ROOM    512u            /* A path's 511 bytes at most, and its 0 */



static char* Line (char* const Argv[])
/* Argv[1] on as one command line, malloc()'s; 0 and errno if it can't be */
{
    char* L = malloc (ARGMAX + 1);
    unsigned N = 0;
    unsigned K;
    unsigned I;
    int Quote;

    if (L == 0) {
        errno = ENOMEM;
        return 0;
    }
    for (I = 1; Argv[0] != 0 && Argv[I] != 0; ++I) {
        K = strlen (Argv[I]);
        if (strchr (Argv[I], '"') != 0) {
            free (L);
            errno = EINVAL;
            return 0;
        }
        Quote = K == 0 || strchr (Argv[I], ' ') != 0;
        if (N + (N != 0) + K + (Quote? 2 : 0) > ARGMAX) {
            free (L);
            errno = E2BIG;
            return 0;
        }
        if (N != 0) {
            L[N++] = ' ';
        }
        if (Quote) {
            L[N++] = '"';
        }
        memcpy (L + N, Argv[I], K);
        N += K;
        if (Quote) {
            L[N++] = '"';
        }
    }
    L[N] = 0;
    return L;
}



static int Run (const char* Path, const char* Args)
/* PROC_RUN: the exit code, or -1 and errno */
{
    struct oodos_proc_run B;
    unsigned E;

    B.len = sizeof (B);
    B.flags = 0;
    B.path = Path;
    B.args = Args;
    E = oodos_callp (PROC_RUN, &B);
    if (E == E_BADPROG || E == E_UNSUPP) {
        errno = ENOEXEC;
        return -1;
    }
    if (E != 0) {
        return __oodos_fail (E);
    }
    if (oodos_x == PW_BREAK) {
        errno = EINTR;
        return -1;
    }
    if (oodos_x != PW_EXIT) {
        errno = EFAULT;
        return -1;
    }
    return (int) oodos_a;
}



int spawnv (int Mode, const char* Path, char* const Argv[])
{
    char* Args;
    int R;

    if (Mode != P_WAIT) {
        errno = EINVAL;
        return -1;
    }
    if ((Args = Line (Argv)) == 0) {
        return -1;
    }
    R = Run (Path, Args);
    free (Args);
    return R;
}



static int IsProgram (const char* Path)
/* Path names a program, as the shell judges it: a file whose name ends .816
** or whose type is X816, or a folder that is a bundle
*/
{
    struct oodos_fs_info I;
    size_t N = strlen (Path);

    I.len = sizeof (I);
    I.handle = 0;
    I.path = Path;
    I.which = 0;
    I.reserved = 0;
    if (oodos_callp (FS_INFO, &I) != 0) {
        return 0;
    }
    if (I.kind == FSK_FOLDER) {
        return (I.flags & FSF_BUNDLE) != 0;
    }
    return memcmp (I.type, "X816", 4) == 0 || (N >= 4 && strcmp (Path + N - 4, ".816") == 0);
}



int spawnvp (int Mode, const char* File, char* const Argv[])
{
    static const char* const Dirs[2] = { "", "SYSTEM:/System/Commands/" };
    static const char* const Ends[3] = { "", ".816", ".APP" };
    char* Try;
    char* Args;
    size_t N = strlen (File);
    unsigned D;
    unsigned K;
    unsigned Places;
    int R = -1;

    if (Mode != P_WAIT) {
        errno = EINVAL;
        return -1;
    }
    if ((Try = malloc (ROOM)) == 0) {
        errno = ENOMEM;
        return -1;
    }
    /* A path is run as it is, not looked for */
    Places = strchr (File, ':') != 0 || strchr (File, '/') != 0? 1 : 2;
    errno = ENOENT;
    for (D = 0; D < Places; ++D) {
        for (K = 0; K < 3; ++K) {
            if (strlen (Dirs[D]) + N + strlen (Ends[K]) >= ROOM) {
                continue;
            }
            strcpy (Try, Dirs[D]);
            strcat (Try, File);
            strcat (Try, Ends[K]);
            if (IsProgram (Try)) {
                if ((Args = Line (Argv)) != 0) {
                    R = Run (Try, Args);
                    free (Args);
                }
                free (Try);
                return R;
            }
        }
    }
    free (Try);
    errno = ENOENT;
    return -1;
}
