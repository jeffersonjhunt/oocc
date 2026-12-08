/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(c): memcpy, memmove and memset between and within the places C's data lives (plans/c4-large-data.md,
** C4(c) tests): static data (the data bank, bank 2 in the large model), a local (bank 0), the heap (bank 4) and,
** in the large model, buffers in banks 6, 7 and 8 made from longs. Every pair, both ways, at lengths 0, 1, odd and
** even; memmove over an overlap upward and downward in each place; and in the large model memset and memmove at a
** bank's end (to $06FFFE, its last byte untouched) and 65,535 bytes, a whole bank but its last byte, set and copied
** between banks. Seen to fail (each in a scratch copy of the library): the stub's banks swapped (the copy goes the
** other way), MVN where memmove needs MVP (an overlap upward copied over itself), memset's count one short; and
** (C4(d)) memcpy's stub given the destination's bank for both, a copy within one bank (3). expect: 42 */
#include <stdlib.h>
#include <string.h>

#define N 300

static unsigned char S[N];

static void Fill (unsigned char* p, unsigned n, unsigned seed)
{
    unsigned char v = (unsigned char) seed;
    unsigned i;
    for (i = 0; i < n; ++i) {
        p[i] = v;
        v += 7;
    }
}

/* 1 if p[0..n) is the pattern Fill gave with seed, from its index from on */
static int Is (const unsigned char* p, unsigned n, unsigned seed, unsigned from)
{
    unsigned char v = (unsigned char) (seed + from * 7u);
    unsigned i;
    for (i = 0; i < n; ++i) {
        if (p[i] != v) {
            return 0;
        }
        v += 7;
    }
    return 1;
}

static const unsigned Lens[] = { 0, 1, 7, 8, 255, N };

int main (void)
{
    unsigned char L[N];
    unsigned char* B[4];
    unsigned a, b, k;

    B[0] = S;
    B[1] = L;
    B[2] = malloc (N);
#ifdef __OOCC_LARGE__
    B[3] = (unsigned char*) 0x060100L;
#else
    B[3] = malloc (N);
#endif
    if (B[2] == 0 || B[3] == 0) return 1;

    /* Every pair, both ways */
    for (a = 0; a < 4; ++a) {
        for (b = 0; b < 4; ++b) {
            if (a == b) continue;
            Fill (B[a], N, a + 3);
            for (k = 0; k < sizeof Lens / sizeof Lens[0]; ++k) {
                unsigned n = Lens[k];
                memset (B[b], 0xEE, N);
                if (memcpy (B[b], B[a], n) != B[b]) return 2;
                if (!Is (B[b], n, a + 3, 0)) return 3;
                if (n < N && B[b][n] != 0xEE) return 4;
                if (B[b][N - 1] != (n == N? (unsigned char) ((N - 1) * 7u + a + 3) : 0xEE)) return 5;
                memset (B[b], 0x5A, n);
                if (n > 0 && (B[b][0] != 0x5A || B[b][n - 1] != 0x5A)) return 6;
                if (n < N && B[b][n] == 0x5A) return 7;
            }
        }
    }
    /* Overlaps, each way, in each place */
    for (a = 0; a < 4; ++a) {
        Fill (B[a], N, 11);
        if (memmove (B[a] + 10, B[a], 201) != B[a] + 10) return 8;    /* upward: from the end down */
        if (!Is (B[a] + 10, 201, 11, 0) || !Is (B[a], 10, 11, 0)) return 9;
        Fill (B[a], N, 12);
        memmove (B[a], B[a] + 9, 201);                                  /* downward */
        if (!Is (B[a], 201, 12, 9) || !Is (B[a] + 210, N - 210, 12, 210)) return 10;
    }
#ifdef __OOCC_LARGE__
    {
        unsigned char* End = (unsigned char*) 0x06FFF0L;    /* 15 bytes to $06FFFE */
        unsigned char* Last = (unsigned char*) 0x06FFFFL;   /* the bank's last byte: no C object's */
        unsigned char* G = (unsigned char*) 0x070000L;
        unsigned char* H = (unsigned char*) 0x080000L;
        *Last = 0x77;
        End[-1] = 0x66;
        memset (End, 0xA5, 15);
        if (End[-1] != 0x66 || End[0] != 0xA5 || End[14] != 0xA5 || *Last != 0x77) return 11;
        Fill (End, 15, 5);
        memmove (End + 1, End, 14);
        if (!Is (End + 1, 14, 5, 0) || *Last != 0x77) return 12;
        /* A whole bank but its last byte */
        G[0xFFFF] = 0x77;
        H[0xFFFF] = 0x78;
        memset (G, 0x3C, 0xFFFF);
        if (G[0] != 0x3C || G[0x8000] != 0x3C || G[0xFFFE] != 0x3C || G[0xFFFF] != 0x77) return 13;
        G[0] = 1;
        G[0xFFFE] = 2;
        if (memcpy (H, G, 0xFFFF) != H) return 14;
        if (H[0] != 1 || H[0x7FFF] != 0x3C || H[0xFFFE] != 2 || H[0xFFFF] != 0x78) return 15;
        memmove (G, H + 1, 0xFFFE);
        if (G[0] != 0x3C || G[0xFFFD] != 2 || G[0xFFFE] != 2 || G[0xFFFF] != 0x77) return 16;
    }
#endif
    return 42;
}
