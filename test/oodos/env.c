/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 158: argv[0], getenv, setenv and unsetenv under OODOS 2.14
** (oodos.lib's args.c, getenv.c and setenv.c), run by test/oodos/env.sh.
**
**     ENV path                 says "argv0: " and its argv[0]
**     ENV parent               the checks below; "env: parent: passed" or a
**                              "FAIL:" line for each that failed
**     ENV with NAME=VALUE PROG ARGS...
**                              NAME set, then PROG (a full path) run with
**                              ARGS by spawnv; its exit code is ENV's
**     ENV child, ENV grandchild    run by "parent" itself
**     ENV spawnvp              spawnvp's search of PATH (oocc#163), below
**
** "parent": variables set by setenv are seen by getenv, whatever the case of
** the name asked for; a pointer getenv gave keeps its value through later
** getenv calls (the library's copy isn't read again for them); setenv with
** overwrite 0 keeps a value, with 1 replaces it; unsetenv removes one, and
** removing one that isn't set isn't an error; a bad name is EINVAL. Then a
** child, run by spawnv on argv[0], must see the variables that are set and
** not the one removed; it sets one of its own and runs a grandchild, which
** must see both; and back in the parent, the child's variable must not be
** set (a child gets a copy, never its parent's).
**
** "spawnvp" (oocc#163, step 2 of oodos#214), run from T:/ with PROG.816 (a
** copy of ENV.816) in T:/P1, T:/P2 and T:/REL/BIN: for each case, PATH set
** (or unset), a folder made current, then spawnvp (P_WAIT, NAME, "path"). It
** says "spawnvp: CASE", and the program found says its argv[0] on the next
** line, then "spawnvp: CASE: R" and, for -1, errno's name. env.sh checks
** each case's argv[0] line, or that it ran nothing and gave ENOENT.
*/

#include <errno.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int Fails;

static void Check (int Ok, const char* What)
{
    if (!Ok) {
        printf ("FAIL: %s\n", What);
        ++Fails;
    }
}

static int Is (const char* Name, const char* Want)
/* getenv (Name) is Want (0: not set) */
{
    const char* V = getenv (Name);
    if (Want == 0) {
        return V == 0;
    }
    return V != 0 && strcmp (V, Want) == 0;
}

static int Run (const char* Self, char* Mode)
{
    char* Argv[3];

    Argv[0] = (char*) Self;
    Argv[1] = Mode;
    Argv[2] = 0;
    return spawnv (P_WAIT, Self, Argv);
}

static int Parent (const char* Self)
{
    const char* A;
    const char* B;

    Check (Self[0] != 0, "argv[0] is empty");
    Check (Is ("OOCCT_A", 0), "OOCCT_A set at the start");
    Check (setenv ("OOCCT_A", "one", 1) == 0, "setenv OOCCT_A");
    Check (setenv ("OOCCT_B", "two words", 1) == 0, "setenv OOCCT_B");
    Check (setenv ("OOCCT_GONE", "x", 1) == 0, "setenv OOCCT_GONE");

    A = getenv ("OOCCT_A");
    B = getenv ("OOCCT_B");
    Check (A != 0 && strcmp (A, "one") == 0, "getenv OOCCT_A");
    Check (B != 0 && strcmp (B, "two words") == 0, "getenv OOCCT_B");
    Check (Is ("oocct_a", "one"), "getenv oocct_a, the name in another case");
    Check (Is ("OOCCT", 0) && Is ("OOCCT_AB", 0), "getenv of a name's prefix, or a longer name");
    /* A's pointer, after more getenv calls: the same, and its value */
    Check (getenv ("OOCCT_A") == A && getenv ("NOT_SET_AT_ALL") == 0, "getenv's pointer changed");
    Check (strcmp (A, "one") == 0 && strcmp (B, "two words") == 0, "getenv's value changed by a later getenv");

    Check (setenv ("OOCCT_A", "uno", 0) == 0 && Is ("OOCCT_A", "one"), "setenv with overwrite 0 replaced a value");
    Check (setenv ("OOCCT_A", "uno", 1) == 0 && Is ("OOCCT_A", "uno"), "setenv with overwrite 1");
    Check (unsetenv ("OOCCT_GONE") == 0 && Is ("OOCCT_GONE", 0), "unsetenv OOCCT_GONE");
    Check (unsetenv ("OOCCT_NEVER") == 0, "unsetenv of a name not set");

    errno = 0;
    Check (setenv ("", "x", 1) == -1 && errno == EINVAL, "setenv of an empty name isn't EINVAL");
    errno = 0;
    Check (setenv ("A=B", "x", 1) == -1 && errno == EINVAL, "setenv of a name with '=' isn't EINVAL");
    errno = 0;
    Check (setenv ("1X", "x", 1) == -1 && errno == EINVAL, "setenv of a name OODOS refuses isn't EINVAL");
    Check (Is ("OOCCT_A", "uno") && Is ("OOCCT_B", "two words"), "a refused setenv changed the variables");

    Check (Run (Self, "child") == 0, "the child failed");
    Check (Is ("OOCCT_C", 0), "the child's variable is set in its parent");
    Check (Is ("OOCCT_A", "uno"), "OOCCT_A changed by the child");
    return Fails;
}

static int Child (const char* Self)
{
    Check (Is ("OOCCT_A", "uno"), "the child: OOCCT_A");
    Check (Is ("OOCCT_B", "two words"), "the child: OOCCT_B");
    Check (Is ("OOCCT_GONE", 0), "the child: OOCCT_GONE, removed, is set");
    Check (setenv ("OOCCT_C", "three", 1) == 0, "the child: setenv OOCCT_C");
    Check (setenv ("OOCCT_A", "changed", 1) == 0, "the child: setenv OOCCT_A");
    Check (Run (Self, "grandchild") == 0, "the grandchild failed");
    return Fails;
}

static int Grandchild (void)
{
    Check (Is ("OOCCT_A", "changed"), "the grandchild: OOCCT_A, as the child set it");
    Check (Is ("OOCCT_B", "two words"), "the grandchild: OOCCT_B");
    Check (Is ("OOCCT_C", "three"), "the grandchild: OOCCT_C");
    return Fails;
}

/* PATH: 0 unsets it */
static void Path (const char* V)
{
    if (V == 0) {
        Check (unsetenv ("PATH") == 0, "unsetenv PATH");
    } else {
        Check (setenv ("PATH", V, 1) == 0, "setenv PATH");
    }
}

static void Try (const char* Case, const char* Dir, const char* Name)
{
    static char* Argv[] = { "", "path", 0 };
    int R;

    Check (chdir (Dir) == 0, "chdir");
    printf ("spawnvp: %s\n", Case);
    fflush (stdout);
    errno = 0;
    R = spawnvp (P_WAIT, Name, Argv);
    printf ("spawnvp: %s: %d%s\n", Case, R, R == -1 && errno == ENOENT ? " ENOENT" : R == -1 ? " other" : "");
    fflush (stdout);
}

/* An entry M characters long naming T:/P1, by doubled '/'s */
static char* Long (char* B, unsigned M, const char* Then)
{
    memcpy (B, "T:/P1", 5);
    memset (B + 5, '/', M - 5);
    strcpy (B + M, Then);
    return B;
}

static int Spawnvp (void)
{
    static char B[520];

    Path ("T:/NOPE;T:/P2");
    Try ("later", "T:/", "PROG");
    Path ("T:/P1;T:/P2");
    Try ("order", "T:/", "PROG");
    Path ("T:/P2;T:/P1");
    Try ("order2", "T:/", "PROG");
    Try ("typed", "T:/", "PROG.816");
    Path ("BIN;T:/P2");
    Try ("relative", "T:/REL", "PROG");
    Try ("relative2", "T:/", "PROG");
    Path ("..;../P2");
    Try ("dotdot", "T:/P1", "PROG");
    Path (".");
    Try ("dot", "T:/P1", "PROG");
    Path ("/P2");
    Try ("root", "T:/P1", "PROG");
    Path (";; ;T:/NOPE;NOVOL:/X;T:/LIST.TXT;  T:/P2  ;T:/P1");
    Try ("skipped", "T:/", "PROG");
    /* An entry (ending in '/', so none is added) whose path with PROG.APP is
    ** 511 characters, OODOS's longest: looked in
    */
    Path (Long (B, 503, ";T:/P2"));
    Try ("longest", "T:/", "PROG");
    /* One character more: passed over whole, never cut short */
    Path (Long (B, 504, ";T:/P2"));
    Try ("toolong", "T:/", "PROG");
    Path (0);
    Try ("unset", "T:/", "PROG");
    Try ("unsetpath", "T:/", "T:/P2/PROG");
    Try ("unsetrel", "T:/P1", "./PROG");
    setenv ("PATH", "", 1);             /* (OODOS may take this as unset) */
    Try ("empty", "T:/", "PROG");
    Path ("; ;;");
    Try ("noentry", "T:/", "PROG");
    Path ("T:/P1");
    Try ("nothere", "T:/", "NOPROG");
    Check (chdir ("T:/") == 0, "chdir T:/");
    return Fails;
}

static int With (int argc, char** argv)
{
    char* Eq;

    if (argc < 4 || (Eq = strchr (argv[2], '=')) == 0) {
        printf ("FAIL: ENV with NAME=VALUE PROG ARGS...\n");
        return 255;
    }
    *Eq = 0;
    if (setenv (argv[2], Eq + 1, 1) != 0) {
        printf ("FAIL: setenv %s\n", argv[2]);
        return 255;
    }
    return spawnv (P_WAIT, argv[3], argv + 3);
}

int main (int argc, char** argv)
{
    int R;

    if (argc >= 2 && strcmp (argv[1], "path") == 0) {
        printf ("argv0: %s\n", argv[0]);
        return 0;
    }
    if (argc >= 2 && strcmp (argv[1], "with") == 0) {
        return With (argc, argv);
    }
    if (argc >= 2 && strcmp (argv[1], "parent") == 0) {
        R = Parent (argv[0]);
        printf ("env: parent: %s\n", R == 0 ? "passed" : "failed");
        return R;
    }
    if (argc >= 2 && strcmp (argv[1], "spawnvp") == 0) {
        R = Spawnvp ();
        printf ("env: spawnvp: %s\n", R == 0 ? "passed" : "failed");
        return R;
    }
    if (argc >= 2 && strcmp (argv[1], "child") == 0) {
        return Child (argv[0]);
    }
    if (argc >= 2 && strcmp (argv[1], "grandchild") == 0) {
        return Grandchild ();
    }
    printf ("FAIL: ENV path | parent | spawnvp | with NAME=VALUE PROG ARGS...\n");
    return 255;
}
