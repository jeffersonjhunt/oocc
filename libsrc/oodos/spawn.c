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
** for File as OODOS's shell does from OODOS 2.15 (oodos issue 214; the User's
** Guide, chapter 2, "Programs"): a name with a ':' or a '/' is run as it is;
** any other is looked for in PATH's entries alone (getenv), in order. PATH is
** split at each ';', the spaces and tabs at either end of an entry dropped,
** and an empty entry passed over. An entry names a folder, read when it is
** used, so a relative one ("BIN", "../BIN", "/BIN", "TOOLS:BIN") is read from
** the current folder; "." is the bare name. The entry and the name are joined
** with a '/' unless the entry ends in '/' or ':'. In each entry the name is
** tried as given, then with .816, then with .APP added, the first that is a
** program (a name ending .816 or the type X816, or a folder that is a bundle).
** A path built may be 511 characters; an entry too long for one with the name
** and ".APP" is passed over whole, never cut short. With PATH unset or empty
** (and on an OODOS before 2.14, which has no environment) only a path runs: a
** bare name is ENOENT. No folder is built in, and nothing comes before PATH's
** order (the shell's old "commands first" rule is gone from it too).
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



static int Blank (char C)
{
    return C == ' ' || C == '\t';
}



static int Join (char* Try, const char* S, size_t M, const char* File, size_t N, const char* End)
/* Into Try (ROOM bytes) the entry S (M characters) joined with File (N) and
** End, as the shell's path_join: 0 if the entry is too long for the name and
** ".APP", never cut short
*/
{
    size_t K;

    if (M == 1 && S[0] == '.') {
        M = 0;                          /* The current folder: the bare name */
    }
    K = M + (M != 0 && S[M - 1] != '/' && S[M - 1] != ':');
    if (K + N + 4 >= ROOM) {
        return 0;
    }
    memcpy (Try, S, M);
    if (K > M) {
        Try[M] = '/';
    }
    memcpy (Try + K, File, N);
    strcpy (Try + K + N, End);
    return 1;
}



static int Found (const char* Try, char* const Argv[], int* R)
/* If Try is a program, run it: 1, its result in *R */
{
    char* Args;

    if (!IsProgram (Try)) {
        return 0;
    }
    *R = -1;
    if ((Args = Line (Argv)) != 0) {
        *R = Run (Try, Args);
        free (Args);
    }
    return 1;
}



int spawnvp (int Mode, const char* File, char* const Argv[])
{
    static const char* const Ends[3] = { "", ".816", ".APP" };
    char* Try;
    const char* V;
    const char* S;
    const char* T;
    size_t N = strlen (File);
    size_t M;
    unsigned K;
    int R = -1;

    if (Mode != P_WAIT) {
        errno = EINVAL;
        return -1;
    }
    if ((Try = malloc (ROOM)) == 0) {
        errno = ENOMEM;
        return -1;
    }
    if (strchr (File, ':') != 0 || strchr (File, '/') != 0) {
        /* A path is run as it is, not looked for */
        for (K = 0; K < 3; ++K) {
            if (N + strlen (Ends[K]) < ROOM) {
                strcpy (Try, File);
                strcat (Try, Ends[K]);
                if (Found (Try, Argv, &R)) {
                    free (Try);
                    return R;
                }
            }
        }
    } else {
        /* PATH's entries, in order: unset (or no environment) is none */
        for (V = getenv ("PATH"); V != 0; V = *T != 0? T + 1 : 0) {
            for (T = V; *T != 0 && *T != ';'; ++T) {
            }
            S = V;
            M = (size_t) (T - V);
            while (M != 0 && Blank (*S)) {
                ++S;
                --M;
            }
            while (M != 0 && Blank (S[M - 1])) {
                --M;
            }
            for (K = 0; M != 0 && K < 3; ++K) {
                if (Join (Try, S, M, File, N, Ends[K]) && Found (Try, Argv, &R)) {
                    free (Try);
                    return R;
                }
            }
        }
    }
    free (Try);
    errno = ENOENT;
    return -1;
}
