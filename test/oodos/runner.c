/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc C6(a): the runner, RUNNER.816: runs the programs a list names, one after
** another, by PROC_RUN, and says how each ended (plans/c6-oodos-programs.md,
** part 6; C6(b) runs its suites by it too).
**
**     RUNNER [-k] [-s N] LIST
**
** LIST is a text file, a program a line: its path, a space, and its command
** line (the rest of the line, as OODOS gives it). Blank lines and lines that
** start with '#' are skipped. A line "cd PATH" isn't a run: the runner's
** folder becomes PATH (chdir), and so the folder of the programs after it, or
** the runner says "runner: can't cd to PATH" and ends with 255 (the -s count
** doesn't count it, so it is done after a restart too; test/oodos/asm.sh runs
** test/asm's commands in their own folders by it). For each run it says
**
**     run: LINE
**     ... what the program says ...
**     exit: code N how H          (H: 0 it ended, 1 by Break, 2 by a fault)
**  or exit: error E               (PROC_RUN didn't start it: OODOS's error)
**
** and at the end "runner: N run". With -k it waits for a key after each
** "run:" line, before the program starts (test/oodos/harness.cpp sets its
** stack watch then). The runner's exit code is the number of programs that
** didn't start or ended other than by exit, or 0. With -s N it runs from the
** list's N+1th program on, saying nothing of the first N (the harness starts
** it again so after a run that hung).
**
** Built for the host (-D RUNNER_HOST, by gcc), it does the same by fork and
** exec: the path names a host program, argv[0] is "", and the command line is
** split into argv by OODOS's crt0's rules (oodos's hw/future/oocc-programs.md),
** written here separately from crt0's: spaces separate words, double quotes
** keep spaces and are removed, no escapes. -k is ignored.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RUNNER_HOST
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#else
#include <oodos.h>
#include <unistd.h>
#endif

static char Line[300];



#ifdef RUNNER_HOST

static char  Words[300];
static char* Argv[140];

/* Run Path with Args: 0 and *Code, *How; else an error */
static unsigned Run (const char* Path, const char* Args, unsigned* Code, unsigned* How)
{
    char*  W = Words;
    int    N = 0;
    int    Status;
    pid_t  Pid;

    Argv[N++] = "";
    while (*Args) {
        int InQuote = 0;
        if (*Args == ' ') {
            ++Args;
            continue;
        }
        Argv[N++] = W;
        for (; *Args && (InQuote || *Args != ' '); ++Args) {
            if (*Args == '"') {
                InQuote = !InQuote;
            } else {
                *W++ = *Args;
            }
        }
        *W++ = 0;
    }
    Argv[N] = 0;
    fflush (stdout);
    Pid = fork ();
    if (Pid < 0) {
        return 1;
    }
    if (Pid == 0) {
        execv (Path, Argv);
        _exit (127);
    }
    if (waitpid (Pid, &Status, 0) < 0) {
        return 1;
    }
    if (WIFEXITED (Status)) {
        if (WEXITSTATUS (Status) == 127) {
            return 4;                   /* as E_NOTFOUND */
        }
        *Code = (unsigned) WEXITSTATUS (Status);
        *How = 0;
    } else {
        *Code = 8;                      /* as E_FAULT */
        *How = 2;
    }
    return 0;
}

#else

static unsigned Run (const char* Path, const char* Args, unsigned* Code, unsigned* How)
{
    struct oodos_proc_run B;
    unsigned E;

    B.len = sizeof (B);
    B.flags = 0;
    B.path = Path;
    B.args = Args;
    fflush (stdout);
    E = oodos_callp (PROC_RUN, &B);
    *Code = oodos_a;
    *How = oodos_x;
    return E;
}

#endif



int main (int argc, char** argv)
{
    FILE*    List;
    int      Key = 0;
    int      A = 1;
    unsigned Skip = 0;
    unsigned Runs = 0;
    unsigned Bad = 0;

    if (A < argc && strcmp (argv[A], "-k") == 0) {
        Key = 1;
        ++A;
    }
    if (A + 1 < argc && strcmp (argv[A], "-s") == 0) {
        Skip = (unsigned) atoi (argv[A + 1]);
        A += 2;
    }
    if (A + 1 != argc) {
        printf ("usage: RUNNER [-k] [-s N] LIST\n");
        return 255;
    }
    if ((List = fopen (argv[A], "r")) == 0) {
        printf ("runner: can't open %s\n", argv[A]);
        return 255;
    }
    while (fgets (Line, sizeof (Line), List) != 0) {
        char*    Args;
        unsigned Code = 0, How = 0, E;
        size_t   N = strlen (Line);

        while (N > 0 && (Line[N - 1] == '\n' || Line[N - 1] == '\r')) {
            Line[--N] = 0;
        }
        if (N == 0 || Line[0] == '#') {
            continue;
        }
        if (strncmp (Line, "cd ", 3) == 0) {
            if (chdir (Line + 3) != 0) {
                printf ("runner: can't cd to %s\n", Line + 3);
                return 255;
            }
            continue;
        }
        if (Skip > 0) {
            --Skip;
            continue;
        }
        printf ("run: %s\n", Line);
        fflush (stdout);
#ifndef RUNNER_HOST
        if (Key) {
            oodos_call (CON_IN, 0);
        }
#else
        (void) Key;
#endif
        Args = strchr (Line, ' ');
        if (Args != 0) {
            *Args++ = 0;
        } else {
            Args = Line + N;
        }
        ++Runs;
        E = Run (Line, Args, &Code, &How);
        if (E != 0) {
            printf ("exit: error %u\n", E);
            ++Bad;
        } else {
            printf ("exit: code %u how %u\n", Code, How);
            Bad += How != 0;
        }
    }
    fclose (List);
    printf ("runner: %u run\n", Runs);
    return (int) Bad;
}
