/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: the lean start (plans/lean-start.md). A file opened, written (a stream fopen() opens on a file is fully
** buffered, so what was written waits in its buffer) and never closed: _Exit's hook flushes and closes it, so after
** the run LEAN.TXT holds "held after exit". Its output must be unclosed.out exactly. expect: 0 */
#include <stdio.h>

int main (void)
{
    FILE* f = fopen ("LEAN.TXT", "w");

    if (f == 0) {
        printf ("LEAN.TXT didn't open\n");
        return 1;
    }
    fputs ("held after exit", f);
    printf ("LEAN.TXT written, not closed\n");
    return 0;
}
