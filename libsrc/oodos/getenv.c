/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: getenv() under OODOS 2.x (<stdlib.h>), in oodos.lib in place of
** OOCLib's, which finds nothing (oocc#158; oodos#40's design, section 2). The
** program's environment, which OODOS 2.14 keeps for each process and copies
** from its caller at each load, is read whole by PROC_ENVLIST once, into a
** copy on the heap of its exact size, and getenv() gives pointers into the
** copy. So a pointer getenv() gave stays valid, and its value as it was,
** through later calls of getenv(), until the program sets or removes a
** variable (setenv.c's setenv() and unsetenv() drop the copy, as POSIX
** allows, and the next getenv() reads it again): oocc's own searchpath.c
** keeps such a pointer. A name is found without case, as OODOS compares
** names. On an OODOS before 2.14 (E_NOFUNC), or with no memory for the copy,
** there is no variable: 0.
*/

#include <stdlib.h>
#include <oodos.h>

/* The copy, each variable as NAME=VALUE and a 0, then a final 0; 0 until
** read
*/
static char* Env;



static char* Read (void)
/* The environment into a new copy of its exact size, or 0 */
{
    struct oodos_proc_cwd B;
    unsigned Cap = 256;
    unsigned E;
    char*    Buf;
    char*    Fit;

    for (;;) {
        Buf = malloc (Cap);
        if (Buf == 0) {
            return 0;
        }
        B.len = sizeof (B);
        B.cap = Cap;
        B.buf = Buf;
        E = oodos_callp (PROC_ENVLIST, &B);
        if (E == 0) {
            break;
        }
        free (Buf);
        /* E_BADARG: it doesn't fit, but ENV_MAX and the final 0 always do */
        if (E != E_BADARG || Cap > ENV_MAX) {
            return 0;
        }
        Cap = ENV_MAX + 1;
    }
    /* A the variables' length, the final 0 not counted */
    Fit = realloc (Buf, oodos_a + 1);
    return Fit != 0 ? Fit : Buf;
}



void __oodos_envdrop (void)
/* The copy freed, after the environment changed: the next getenv() reads it
** again
*/
{
    free (Env);
    Env = 0;
}



static int Upper (int C)
/* C in upper case, if it is a letter: a name is letters, digits and '_' */
{
    return (C >= 'a' && C <= 'z') ? C - ('a' - 'A') : C;
}



char* getenv (const char* Name)
{
    char* V;

    if (Env == 0 && (Env = Read ()) == 0) {
        return 0;
    }
    for (V = Env; *V != 0; ) {
        const char* N = Name;
        while (*V != '=' && *N != 0 && Upper (*V) == Upper (*N)) {
            ++V;
            ++N;
        }
        if (*V == '=' && *N == 0) {
            return V + 1;
        }
        while (*V++ != 0) {
        }
    }
    return 0;
}
