/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#265: read-only data outside the data bank, cc65 --far-rodata. test/oodos/run.sh builds it with the option and
** farrodata_ext.c, links it by src/oodos-tools.cfg (CC65.816's link: FARRODATA a bank of its own, the data segment
** another), and compares what it says with its host build's. Each case reads read-only data by name in a way the
** compiler reaches it by its own code: a literal's bytes, const tables of each size by a constant and a variable
** index, a const struct's members, a table of pointers, a static const local, an extern const from another file,
** a file scope compound literal, a local aggregate's and a compound literal's initial images, and a goto out of a
** block, whose stack adjustment is a word in read-only data. A read through DBR would get the data bank's bytes at
** the same offset, not these. */
#include <stdio.h>

struct rec { char tag; int n; long big; const char *name; };

extern const int ext_tab[6];
extern const long ext_long;

static const signed char cc[8] = { 3, -1, 7, 120, -128, 0, 55, 9 };
static const unsigned char uc[5] = { 200, 1, 255, 128, 64 };
static const int ii[7] = { 1000, -2000, 30000, -32767 - 1, 32767, 0, 77 };
static const long ll[4] = { 100000L, -7L, 0x7FFFFFFFL, -0x7FFFFFFFL - 1 };
static const long long qq[3] = { 1234567890123LL, -5LL, 0x7FFFFFFFFFFFFFFFLL };
static const char *const names[4] = { "zero", "one", "two", "three" };
static const struct rec recs[3] = {
    { 'a', 11, 1100000L, "first" }, { 'b', -22, -2200000L, "second" }, { 'c', 333, 33000000L, "third" }
};
static const int *const lit = (const int[]) { 41, 42, 43 };

struct pt { int x, y; char c; };

static int pick (int i)
/* a variable index the compiler can't fold */
{
    return i;
}

static int out_of_block (int k)
{
    int r = 0;
    {
        int a[4] = { 9, 8, 7, 6 };
        if (k > 1) {
            goto out;
        }
        r = a[k];
    }
    r += 100;
out:
    return r + k;
}

int main (void)
{
    static const char local[] = "local static";
    int i;
    long sum = 0;

    printf ("literal %c %c %c\n", "abcdefgh"[2], "abcdefgh"[pick (5)], "xyz"[pick (0)]);
    for (i = 0; i < 8; ++i) {
        sum += cc[pick (i)];
    }
    printf ("chars %d %d %d %ld\n", cc[1], cc[4], cc[pick (6)], sum);
    printf ("uchars %u %u %u\n", uc[0], uc[pick (2)], (unsigned) (uc[3] + uc[pick (4)]));
    sum = 0;
    for (i = 0; i < 7; ++i) {
        sum += ii[pick (i)];
    }
    printf ("ints %d %d %d %ld %d\n", ii[2], ii[pick (3)], ii[6] & 0x0F, sum, ii[pick (1)] < ii[pick (6)]);
    printf ("longs %ld %ld %ld %ld\n", ll[0], ll[pick (1)], ll[2], ll[pick (3)]);
    printf ("long longs %lld %lld %d\n", qq[0], qq[pick (1)], qq[pick (2)] == 0x7FFFFFFFFFFFFFFFLL);
    printf ("names %s %s %c\n", names[1], names[pick (3)], names[pick (2)][1]);
    for (i = 0; i < 3; ++i) {
        printf ("rec %c %d %ld %s\n", recs[pick (i)].tag, recs[pick (i)].n, recs[pick (i)].big, recs[i].name);
    }
    printf ("rec1 %d %ld\n", recs[1].n, recs[2].big);
    printf ("local %s %c %c\n", local, local[0], local[pick (6)]);
    printf ("ext %d %d %ld\n", ext_tab[4], ext_tab[pick (5)], ext_long);
    printf ("lit %d %d\n", lit[0], lit[pick (2)]);
    {
        struct pt p = { -5, 6, 'q' };
        int a[5] = { 10, 20, 30, 40, 50 };
        printf ("auto %d %d %c %d %d\n", p.x, p.y, p.c, a[pick (3)], a[4]);
        for (i = 0; i < 3; ++i) {
            const int *t = (const int[]) { i, i * 2, 99 };
            printf ("tmp %d %d %d\n", t[0], t[1], t[pick (2)]);
        }
    }
    printf ("goto %d %d %d\n", out_of_block (0), out_of_block (1), out_of_block (3));
    return 0;
}
