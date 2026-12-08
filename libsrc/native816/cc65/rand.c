/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: rand() and srand() with cc65's sequence (libsrc/common/rand.s, which test/corpus/val/rand.c checks), in place
** of PDCLib's: C leaves the sequence to the library. A 32-bit LCG; each result is the top two bytes, reversed,
** XORed with the bottom two, less its top bit. The seed starts as srand(1) leaves it.
*/
#include <stdlib.h>

static unsigned long Seed = 0xB5B5B4B4UL;      /* srand (1) */

int rand (void)
{
    unsigned s0, s1, s2, s3;
    Seed = Seed * 0x01010101UL + 0xB3B3B3B3UL;
    s0 = (unsigned) Seed & 0xFF;
    s1 = (unsigned) (Seed >> 8) & 0xFF;
    s2 = (unsigned) (Seed >> 16) & 0xFF;
    s3 = (unsigned) (Seed >> 24);
    return (int) (((s3 ^ s1) | ((s2 ^ s0) << 8)) & 0x7FFF);
}

void srand (unsigned seed)
{
    Seed = seed | ((unsigned long) seed << 16);
    rand ();                    /* as cc65 does: so the first result isn't the seed's */
}
