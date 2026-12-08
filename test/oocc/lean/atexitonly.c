/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the lean start (plans/lean-start.md). main writes nothing and returns 5; the only write is an atexit
** function's, with no newline, so the hook that flushes it at exit is set only after exit() has begun. Its output
** must be atexitonly.out exactly. expect: 5 */
#include <stdio.h>
#include <stdlib.h>

static void late (void)
{
    printf ("written only by an atexit function");
}

int main (void)
{
    atexit (late);
    return 5;
}
