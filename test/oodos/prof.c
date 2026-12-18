/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** prof.c: test/oodos/profile.sh's program, profiled under OODOS (oodosrun -p): a little work in a few functions, a
** recursion among them, a block move (memcpy's stub on the stack, in LARGE), and a line of output, the same however
** it is loaded.
*/
#include <stdio.h>
#include <string.h>

static unsigned fib (unsigned n)
{
    return n < 2 ? n : fib (n - 1) + fib (n - 2);
}

static unsigned long sum (const unsigned char* p, unsigned n)
{
    unsigned long s = 0;
    while (n--) {
        s = s * 31 + *p++;
    }
    return s;
}

static unsigned char buf[600], copy[600];

static void fill (unsigned seed)
{
    unsigned i;
    for (i = 0; i < sizeof buf; ++i) {
        seed = seed * 25173u + 13849u;
        buf[i] = (unsigned char) (seed >> 8);
    }
}

int main (void)
{
    unsigned i;
    unsigned long h = 0;
    for (i = 0; i < 4; ++i) {
        fill (i);
        memcpy (copy, buf, sizeof buf);
        h ^= sum (copy, sizeof copy);
    }
    printf ("fib %u, hash %08lx, %u\n", fib (15), h, (unsigned) strlen ("profile"));
    return 0;
}
