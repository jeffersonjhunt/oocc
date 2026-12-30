/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: oodos.lib's POSIX functions (feat/ooclib-posix): getcwd, chdir, stat,
** access, isatty, utime, getpid, realpath, and spawnvp and spawnv
** (<process.h>) over PROC_RUN. Run from test/oodos/run.sh's volume, T:, in
** its root: DIR/IN.TXT ("in" and a newline) and FIRST.816 are there. Each
** check prints a line, the same built by the host's gcc and run in the host's
** folder of the same files (spawn there by fork and exec), so run.sh compares
** them; what only OODOS can say (its paths, NAME:/..., its consoles and
** handles, the limits of its command line and dates) is checked under OODOS
** and printed as a fixed line on the host. errno is printed by its name.
*/

#ifndef __OODOS__
#define _XOPEN_SOURCE 700       /* the host's realpath */
#endif

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#ifdef __OODOS__
#include <process.h>
#else
#include <sys/wait.h>
#define P_WAIT  0
#endif

static unsigned Fails;
static char Buf[600];

static const char* Name (int E)
{
    switch (E) {
        case 0:         return "0";
        case ENOENT:    return "ENOENT";
        case ENOTDIR:   return "ENOTDIR";
        case ERANGE:    return "ERANGE";
        case EACCES:    return "EACCES";
        case EINVAL:    return "EINVAL";
        case E2BIG:     return "E2BIG";
        case ENOTTY:    return "ENOTTY";
        default:        return "another";
    }
}

static void Check (int Ok, const char* What)
{
    printf ("%s: %s\n", What, Ok ? "ok" : "FAILED");
    if (!Ok) {
        ++Fails;
    }
}

static void Err (int R, const char* What)
/* R the failure's result, errno its error: say which */
{
    printf ("%s: %s, %s\n", What, R == -1 ? "-1" : "not -1", Name (errno));
    if (R != -1) {
        ++Fails;
    }
}

static int EndsIn (const char* S, const char* End)
{
    size_t N = strlen (S);
    size_t K = strlen (End);
    return N >= K && strcmp (S + N - K, End) == 0;
}

#ifndef __OODOS__
/* The host's spawn: Path in the host's folder, by fork and exec. argv[0] is
** the program's path as OODOS 2.14 and later give it, T:/ and its name: the
** programs spawned are in the root, the folder Spawn runs in (oocc#241)
*/
static int spawnvp (int Mode, const char* File, char* const Argv[])
{
    char Path[300];
    char Arg0[300];
    char* A[16];
    int Status, N;
    pid_t Pid;

    (void) Mode;
    const char* Base = strrchr (File, '/');

    Base = Base != 0 ? Base + 1 : File;
    snprintf (Path, sizeof (Path), "./%s%s", File, strchr (Base, '.') ? "" : ".816");
    snprintf (Arg0, sizeof (Arg0), "T:/%s%s", Base, strchr (Base, '.') ? "" : ".816");
    if (access (Path, X_OK) != 0) {
        errno = ENOENT;
        return -1;
    }
    A[0] = Arg0;
    for (N = 1; N < 15 && Argv[N] != 0; ++N) {
        A[N] = Argv[N];
    }
    A[N] = 0;
    fflush (stdout);
    if ((Pid = fork ()) == 0) {
        execv (Path, A);
        _exit (127);
    }
    waitpid (Pid, &Status, 0);
    return WEXITSTATUS (Status);
}
#endif

static void Cwd (void)
{
    char* P;
    int R;

    P = getcwd (Buf, sizeof (Buf));
#ifdef __OODOS__
    Check (P == Buf && strcmp (Buf, "T:/") == 0, "getcwd: T:/, the volume's root");
#else
    Check (P == Buf, "getcwd: T:/, the volume's root");
#endif
    R = chdir ("DIR");
    P = getcwd (Buf, sizeof (Buf));
#ifdef __OODOS__
    Check (R == 0 && P == Buf && strcmp (Buf, "T:/DIR") == 0, "chdir DIR, getcwd: T:/DIR");
#else
    Check (R == 0 && P == Buf && EndsIn (Buf, "/DIR"), "chdir DIR, getcwd: T:/DIR");
#endif
    Check (fopen ("IN.TXT", "r") != 0, "IN.TXT opened from DIR");
    Check (chdir ("..") == 0 && getcwd (Buf, sizeof (Buf)) != 0 && !EndsIn (Buf, "DIR"), "chdir .., back");
    errno = 0;
    Err (getcwd (Buf, 2) == 0 ? -1 : 0, "getcwd into 2 bytes");
    errno = 0;
    Err (chdir ("NOPE"), "chdir NOPE");
    errno = 0;
    Err (chdir ("DIR/IN.TXT"), "chdir DIR/IN.TXT, a file");
}

static void Stat (void)
{
    struct stat S;
    struct utimbuf U;
    time_t Now;
    FILE* F;

    Check (stat ("DIR/IN.TXT", &S) == 0 && S_ISREG (S.st_mode) && !S_ISDIR (S.st_mode) && S.st_size == 3,
           "stat DIR/IN.TXT: a file of 3 bytes");
    Check (stat ("DIR", &S) == 0 && S_ISDIR (S.st_mode) && !S_ISREG (S.st_mode), "stat DIR: a folder");
    errno = 0;
    Err (stat ("NOPE", &S), "stat NOPE");

    /* utime: a time and back, and now */
    F = fopen ("UT.TXT", "w");
    fputs ("utime", F);
    fclose (F);
    U.actime = U.modtime = 1764849600UL;        /* 2025-12-04 12:00:00 */
    Check (utime ("UT.TXT", &U) == 0 && stat ("UT.TXT", &S) == 0 && S.st_mtime == 1764849600UL,
           "utime 2025-12-04 12:00:00, stat's st_mtime");
    U.modtime = 1764849601UL;
#ifdef __OODOS__
    Check (utime ("UT.TXT", &U) == 0 && stat ("UT.TXT", &S) == 0 && S.st_mtime == 1764849600UL,
           "utime an odd second: kept to 2 seconds");
    U.modtime = 100;
    errno = 0;
    Err (utime ("UT.TXT", &U), "utime before 1980");
#else
    printf ("utime an odd second: kept to 2 seconds: ok\n");
    printf ("utime before 1980: -1, EINVAL\n");
#endif
    Now = time (0);
    Check (utime ("UT.TXT", 0) == 0 && stat ("UT.TXT", &S) == 0 && S.st_mtime + 60 > Now && S.st_mtime < Now + 60,
           "utime now: stat's st_mtime within a minute of time()");
    remove ("UT.TXT");
}

static void Access (void)
{
    Check (access ("DIR/IN.TXT", F_OK) == 0 && access ("DIR/IN.TXT", R_OK | W_OK) == 0, "access DIR/IN.TXT, F, R, W");
    Check (access ("FIRST.816", X_OK) == 0 && access ("DIR", X_OK) == 0, "access X: FIRST.816 and DIR");
    errno = 0;
    Err (access ("DIR/IN.TXT", X_OK), "access X: DIR/IN.TXT");
    errno = 0;
    Err (access ("NOPE", F_OK), "access NOPE");
}

static void Others (void)
{
    char* P;

    Check (getpid () > 0 && getpid () == getpid (), "getpid");
#ifdef __OODOS__
    Check (isatty (0) == 1 && isatty (1) == 1, "isatty 0 and 1: the console");
    errno = 0;
    Check (isatty (5) == 0 && errno == ENOTTY, "isatty of a file's fd: 0, ENOTTY");
#else
    printf ("isatty 0 and 1: the console: ok\n");
    printf ("isatty of a file's fd: 0, ENOTTY: ok\n");
#endif
    P = realpath ("DIR/../DIR/./IN.TXT", Buf);
#ifdef __OODOS__
    Check (P == Buf && strcmp (Buf, "T:/DIR/IN.TXT") == 0, "realpath DIR/../DIR/./IN.TXT: T:/DIR/IN.TXT");
    P = realpath ("/DIR//", 0);
    Check (P != 0 && strcmp (P, "T:/DIR") == 0, "realpath /DIR//, malloc's: T:/DIR");
    free (P);
    Check (realpath ("T:DIR/..", Buf) != 0 && strcmp (Buf, "T:/") == 0, "realpath T:DIR/..: T:/");
#else
    Check (P == Buf && EndsIn (Buf, "/DIR/IN.TXT"), "realpath DIR/../DIR/./IN.TXT: T:/DIR/IN.TXT");
    printf ("realpath /DIR//, malloc's: T:/DIR: ok\n");
    printf ("realpath T:DIR/..: T:/: ok\n");
#endif
    errno = 0;
    Err (realpath ("DIR/NOPE", Buf) == 0 ? -1 : 0, "realpath DIR/NOPE");
}

static void Spawn (void)
{
    static char* const Exit7[] = { "", "exit", "7", 0 };
    static char* const Args[] = { "", "args", "two words", "", "x", 0 };
    int R;

    /* By paths: spawnvp looks for a bare name in PATH alone (oocc#163); the
    ** last case takes PATH away first, as OODOS before 2.14 had none (oocc#241)
    */
    fflush (stdout);
    R = spawnvp (P_WAIT, "./FIRST", Exit7);
    printf ("spawnvp ./FIRST exit 7: %d\n", R);
    fflush (stdout);
    R = spawnvp (P_WAIT, "./FIRST.816", Args);
    printf ("spawnvp ./FIRST.816 args \"two words\" \"\" x: %d\n", R);
    errno = 0;
    Err (spawnvp (P_WAIT, "NOPE", Exit7), "spawnvp NOPE");
#ifdef __OODOS__
    {
        static char* const Quote[] = { "", "a\"b", 0 };
        static char* Long[] = { "", Buf, 0 };
        static char Path[256];
        const char* Was;
        memset (Buf, 'x', 300);
        Buf[300] = 0;
        errno = 0;
        Err (spawnv (P_WAIT, "FIRST.816", Quote), "spawnv with a double quote");
        errno = 0;
        Err (spawnv (P_WAIT, "FIRST.816", Long), "spawnv with 300 characters");
        errno = 0;
        Err (spawnv (P_WAIT, "FIRST", Exit7), "spawnv FIRST, not looked for");
        Was = getenv ("PATH");
        if (Was != 0) {
            strncpy (Path, Was, sizeof (Path) - 1);
            unsetenv ("PATH");
        }
        errno = 0;
        Err (spawnvp (P_WAIT, "FIRST", Exit7), "spawnvp FIRST with no PATH");
        if (Was != 0) {
            setenv ("PATH", Path, 1);
        }
    }
#else
    printf ("spawnv with a double quote: -1, EINVAL\n");
    printf ("spawnv with 300 characters: -1, E2BIG\n");
    printf ("spawnv FIRST, not looked for: -1, ENOENT\n");
    printf ("spawnvp FIRST with no PATH: -1, ENOENT\n");
#endif
}

int main (void)
{
    Cwd ();
    Stat ();
    Access ();
    Others ();
    Spawn ();
    printf ("POSIX: %s\n", Fails == 0 ? "all as expected" : "FAILED");
    return Fails != 0;
}
