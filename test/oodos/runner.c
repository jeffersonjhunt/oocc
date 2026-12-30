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
** test/asm's commands in their own folders by it). A line "mem PATH" isn't a
** run either (oocc#123): the runner says what MEM_INFO gives before PATH is
** loaded and again once PROC_START has loaded it, before it has run (PROC_LIST
** says it has had no ticks; it is started with no command line and collected
** by PROC_WAIT), so the memory a program has for its heap is OODOS's own
** figure, not one worked out from the file:
**
**     mem: before PATH: free F pages, the longest in a bank L, the runner holds H
**     mem: PATH loaded: free F pages, the longest in a bank L, its ticks T
**
** (test/oodos/cc.sh's figures). The host's build says nothing for it, as the
** other lines outside a run aren't compared. For each run it says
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
** exec: the path names a host program, argv[0] is the path OODOS gives a
** program from 2.14 on (PROC_PATH: its file's full path, the runner's own
** folder at the start being T:/, as the volume's root is; oocc#241), and the
** command line is
** split into argv by OODOS's crt0's rules (oodos's hw/future/oocc-programs.md),
** written here separately from crt0's: spaces separate words, double quotes
** keep spaces and are removed, no escapes. -k is ignored.
*/

#ifdef RUNNER_HOST
#define _XOPEN_SOURCE 700               /* realpath */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RUNNER_HOST
#include <limits.h>                     /* PATH_MAX */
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
static char  Root[PATH_MAX];            /* the runner's folder at its start: T:/ */
static char  Full[PATH_MAX + 3];        /* argv[0]: the program's path as OODOS gives it */

/* Path as OODOS names the file, T:/ for Root; "" if it isn't there */
static char* OodosPath (const char* Path)
{
    char*       R = realpath (Path, NULL);
    size_t      N = strlen (Root);
    const char* Rest;

    if (R == 0) {
        return "";
    }
    if (strncmp (R, Root, N) != 0 || (R[N] != '/' && R[N] != 0)) {
        free (R);
        return "";
    }
    Rest = R[N] == '/' ? R + N + 1 : R + N;
    if (strlen (Rest) + 4 > sizeof (Full)) {
        free (R);
        return "";
    }
    strcpy (Full, "T:/");
    strcat (Full, Rest);
    free (R);
    return Full;
}

/* Run Path with Args: 0 and *Code, *How; else an error */
static unsigned Run (const char* Path, const char* Args, unsigned* Code, unsigned* How)
{
    char*  W = Words;
    int    N = 0;
    int    Status;
    pid_t  Pid;

    Argv[N++] = OodosPath (Path);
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

/* "mem PATH" (oocc#123): MEM_INFO before PATH is loaded, and once PROC_START
** has loaded it, while it hasn't run. The calls of OODOS 2.3's interface 2
** that oodos.h doesn't name, from the OODOS 2.x Programmer's Guide.
*/
#define R_PROC_START    0x0404u
#define R_PROC_WAIT     0x0405u
#define R_PROC_LIST     0x0407u

struct r_proc_wait {
    unsigned len, flags, id, code, how, out;
};
struct r_proc_entry {
    unsigned char id, parent, state, flags;
    char          name[16];
    unsigned long ticks;
};
struct r_proc_list {
    unsigned            len, count;
    struct r_proc_entry e[8];
};

static void Mem (const char* Path)
{
    struct oodos_mem_info I;
    struct oodos_proc_run B;
    struct r_proc_wait    W;
    static struct r_proc_list L;
    unsigned              E, Id, K;
    long                  Ticks = -1;

    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    printf ("mem: before %s: free %u pages, the longest in a bank %u, the runner holds %u\n",
            Path, I.free, I.largest1, I.held);
    B.len = sizeof (B);
    B.flags = 0;
    B.path = Path;
    B.args = 0;
    fflush (stdout);
    if ((E = oodos_callp (R_PROC_START, &B)) != 0) {
        printf ("mem: %s: PROC_START error %u\n", Path, E);
        return;
    }
    Id = oodos_a;
    I.len = sizeof (I);
    oodos_callp (MEM_INFO, &I);
    L.len = sizeof (L);
    if (oodos_callp (R_PROC_LIST, &L) == 0) {
        for (K = 0; K < L.count && K < sizeof (L.e) / sizeof (L.e[0]); ++K) {
            if (L.e[K].id == Id) {
                Ticks = (long) L.e[K].ticks;
            }
        }
    }
    printf ("mem: %s loaded: free %u pages, the longest in a bank %u, its ticks %ld\n",
            Path, I.free, I.largest1, Ticks);
    W.len = sizeof (W);
    W.flags = 0;
    W.id = Id;
    oodos_callp (R_PROC_WAIT, &W);
    fflush (stdout);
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

#ifdef RUNNER_HOST
    if (getcwd (Root, sizeof (Root)) == 0) {
        printf ("runner: no folder\n");
        return 255;
    }
#endif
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
        if (strncmp (Line, "mem ", 4) == 0) {
#ifndef RUNNER_HOST
            Mem (Line + 4);
#endif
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
