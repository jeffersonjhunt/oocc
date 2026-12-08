/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(c): the far memcpy measurement (plans/c4-large-data.md, C4(c) point 5), built by farmove.sh in the large
** data model: REPS calls of memcpy(d, a, N), d in the data bank (CROSS 0, the same bank as a) or bank 5 (CROSS 1);
** with EMPTY, the loop alone.
*/
#include <string.h>
static char a[4096];
static char b[4096];
int main(void)
{
    char *d = CROSS? (char *) 0x050000L : b;
    unsigned i;
    for (i = 0; i < REPS; ++i) {
#ifndef EMPTY
        memcpy(d, a, N);
#endif
    }
    return a[0] - d[0];
}
