/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the lean start (plans/lean-start.md). exit(3) with an atexit function that prints, neither with a newline:
** main's output, then the atexit function's, both in stdout's buffer until _Exit flushes it. Had the streams been
** closed before the atexit function ran, its output would be lost; had they not been flushed, all of it. Its output
** must be exit3.out exactly. expect: 3 */
#include <stdio.h>
#include <stdlib.h>

static void last (void)
{
    printf ("then the atexit function's");
}

int main (void)
{
    atexit (last);
    printf ("main's output, ");
    exit (3);
}
