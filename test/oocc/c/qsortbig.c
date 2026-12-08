/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(c) review F1: qsort() of an array larger than 32,767 bytes. qsort stacks the larger of its two parts
** and sorts the smaller; it compared their sizes as ptrdiff_t, 16 bits, so a part over 32,767 bytes compared as
** negative, the smaller part was stacked, and the stack of parts overran (its 32 entries in the large model). The
** array: 16-byte elements whose keys rise and fall in steps of 8 (an organ pipe with runs of equal keys), 65,000
** bytes in bank 6 in the large model, 40,000 from the heap in the small one (whose 64 entries happen to hold).
** Seen to fail in the large model with the old comparison (a scratch copy of qsort.c): it never finishes (254).
** cycles: 200000000 expect: 42 */
#include <stdlib.h>

#define E 16u           /* an element's bytes; its key is the first */

#ifdef __OOCC_LARGE__
#define BYTES 65000u
#else
#define BYTES 40000u
#endif

static int Cmp (const void* a, const void* b)
{
    return (int) *(const unsigned char*) a - (int) *(const unsigned char*) b;
}

int main (void)
{
#ifdef __OOCC_LARGE__
    unsigned char* a = (unsigned char*) 0x060000L;
#else
    unsigned char* a = malloc (BYTES);
#endif
    unsigned n = BYTES / E;
    unsigned i;

    if (a == 0) return 1;
    for (i = 0; i < n; ++i) {
        a[i * E] = (unsigned char) ((i < n / 2? i : n - i) / 8u);
        a[i * E + E - 1] = (unsigned char) i;
    }
    qsort (a, n, E, Cmp);
    for (i = 1; i < n; ++i) {
        if (a[(i - 1) * E] > a[i * E]) return 2;
    }
    return 42;
}
