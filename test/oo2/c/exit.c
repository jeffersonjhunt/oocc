/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C2: oo2-medium.lib's end and its console input on the OO-2 (plans/c2-oo2.md, review F4): exit() from 40 calls
** deep unwinds to crt0 and back to the monitor (oo2run fails if the prompt doesn't come back), after the atexit
** functions in the reverse of their order and the streams flushed; and stdin is the ROM's console, a key at a
** time, Return as '\n', not echoed. exit.keys holds the keys typed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void first (void) { printf ("atexit: first\n"); }
static void second (void) { printf ("atexit: second\n"); }

static int deep (int n)
{
    if (n == 0) {
        printf ("unflushed at exit");   /* no newline: exit() must flush it */
        exit (5);
    }
    return deep (n - 1) + 1;
}

int main (void)
{
    char line[20];
    int c;

    atexit (first);
    atexit (second);
    if (fgets (line, sizeof line, stdin) == 0) return 1;
    printf ("line: %s", line);
    c = getchar ();
    printf ("key: %c %d\n", c, (int) strlen (line));
    deep (40);
    printf ("not reached\n");
    return 0;
}
