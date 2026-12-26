/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc#196: abort(), raise(SIGABRT) and a SIGABRT handler, on OODOS (test/oodos/run.sh, ABORT.816, against
** abort.txt) and in run816 (test/oocc/run.sh, its exit codes). The case is the first argument:
**
**   none       abort() with no handler: SIGABRT's message on stderr, then exit 1 (it mustn't fault or go on)
**   returns    abort() with a handler that returns: the handler runs, then exit 1 (abort() mustn't return)
**   raise      raise(SIGABRT) with a handler that returns: raise() returns, and the program ends with 5
**   jump       abort() with a handler that leaves by longjmp: back at setjmp, and the program ends with 6
**   raisejump  raise(SIGABRT) with a handler that leaves by longjmp: the same, 7
**   again      the jump, then abort() again: the handler was reset to SIG_DFL when it was called, so the second
**              abort() takes the default, exit 1
**
** A line that says "wrong" is never to be reached. The jump cases are oocc#196's: under OODOS, leaving the handler
** by longjmp must put back S, D and r4-r7 as setjmp found them.
*/

#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static jmp_buf Back;
static volatile sig_atomic_t Got;

static void Returns (int Sig)
{
    Got = Sig;
    printf ("abort: handler, SIGABRT %d\n", Sig == SIGABRT);
}

static void Jumps (int Sig)
{
    printf ("abort: handler, SIGABRT %d, jumping\n", Sig == SIGABRT);
    longjmp (Back, 3);
}

int main (int argc, char** argv)
{
    const char* How = argc > 1 ? argv[1] : "";
    int R;

    printf ("abort: %s\n", How);
    if (strcmp (How, "none") == 0) {
        abort ();
    } else if (strcmp (How, "returns") == 0) {
        signal (SIGABRT, Returns);
        abort ();
    } else if (strcmp (How, "raise") == 0) {
        signal (SIGABRT, Returns);
        R = raise (SIGABRT);
        printf ("abort: raise returned %d, got SIGABRT %d\n", R, Got == SIGABRT);
        return 5;
    } else if (strcmp (How, "jump") == 0 || strcmp (How, "raisejump") == 0 || strcmp (How, "again") == 0) {
        signal (SIGABRT, Jumps);
        R = setjmp (Back);
        if (R == 0) {
            if (How[0] == 'r') {
                raise (SIGABRT);
            } else {
                abort ();
            }
            printf ("abort: past the signal (wrong)\n");
            return 2;
        }
        printf ("abort: jumped back, %d\n", R);
        if (How[0] == 'j') {
            return 6;
        }
        if (How[0] == 'r') {
            return 7;
        }
        abort ();
    } else {
        printf ("abort: no such case\n");
        return 2;
    }
    printf ("abort: past abort() (wrong)\n");
    return 0;
}
