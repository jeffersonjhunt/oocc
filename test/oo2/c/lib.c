/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C2: lib/oo2-medium.lib on the OO-2 under its ROM monitor (plans/c2-oo2.md): stdout and stderr to COM1 by the
** ROM, a line's end as CR LF; no files (fopen fails with ENOSYS); no clock; main given argc 0 and argv[0] null;
** data in bank 0: a string, a static, the heap, a long, a struct copied, a call through a function pointer.
** test/oo2/lib.sh compares what it prints with its expected lines. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int count = 3;
static long twice (long x) { return 2 * x; }

int main (int argc, char** argv)
{
    long (*f) (long) = twice;
    char* p;
    struct { int a; char s[6]; } x = { 7, "abc" }, y;

    printf ("oo2 lib: argc %d, argv[0] %s\n", argc, argv[0] == 0? "null" : "set");
    errno = 0;
    printf ("fopen: %s, errno %s\n", fopen ("A.TXT", "r") == 0? "fails" : "opened",
            errno == ENOSYS? "ENOSYS" : "other");
    printf ("time: %ld\n", (long) time (0));
    p = malloc (100);
    strcpy (p, "heap");
    y = x;
    printf ("%s %d %s %ld %ld\n", p, y.a, y.s, f (100000L), 1234567L * count);
    free (p);
    fprintf (stderr, "to stderr\n");
    printf ("done\n");
    return 0;
}
