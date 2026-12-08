/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the lean start (plans/lean-start.md). printf's output with no newline at the end, then a return from main:
** nothing flushes it but _Exit, through the hook the write set. Its output must be nonl.out exactly. expect: 0 */
#include <stdio.h>

int main (void)
{
    printf ("no newline at the end");
    return 0;
}
