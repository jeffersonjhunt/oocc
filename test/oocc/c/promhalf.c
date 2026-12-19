/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#114 (A2), PromoteSlots' packing: a word kept alone takes half of a register of r4-r7, two to a register, so a
** loop of many one-word values (MEDIUM's pointers, unsigned ints) keeps them all; a pair (a long, LARGE's far
** pointer) still takes a register whole. The loops: six words read and written in one loop, three pointers among
** them; a long summed beside words in a loop that calls a function which keeps its own values in r4-r7 (each word
** saved and put back, the halves of one register apart); and the same called from a loop of the caller's, so a
** register's two halves are put back for a caller that holds two values in it. The figures are the host C
** compiler's, from this file built there. Each check returns its own number; all pass: 42. expect: 42 */

#include <stdint.h>

static uint16_t a[60], b[60], c[60];

/* six words: three pointers, a count, two ints stepped */
void blend (uint16_t* to, const uint16_t* p, const uint16_t* q, uint16_t n, uint16_t k, uint16_t m)
{
    while (n--) {
        *to++ = (uint16_t) ((*p++ ^ k) + (*q++ >> 1) + m);
        k = (uint16_t) (k + 0x1357u);
        m = (uint16_t) (m ^ (k >> 3));
    }
}

/* a callee with values of its own in r4-r7 */
uint16_t fold (const uint16_t* p, uint16_t n, uint16_t k)
{
    uint16_t h = k;
    while (n--) {
        h = (uint16_t) ((h << 1 | h >> 15) ^ *p++);
    }
    return h;
}

/* a long and words, a call in the loop */
uint32_t total (const uint16_t* p, uint16_t n, uint16_t k)
{
    uint32_t s = 0x10000UL;
    uint16_t i;
    for (i = 0; i < n; ++i) {
        s += (uint32_t) fold (p + i, 4, k) * 3u + i;
        k = (uint16_t) (k ^ (uint16_t) (i * 7u));
    }
    return s;
}

/* the same from a caller that holds two words in one register and a long */
uint32_t twice (uint16_t n, uint16_t j)
{
    uint32_t r = 7;
    uint16_t x = 1;
    while (n--) {
        r = (r << 1) ^ total (a, 20, x) ^ j;
        x = (uint16_t) (x + j);
        j = (uint16_t) (j * 5u + 1u);
    }
    return r;
}

int main (void)
{
    unsigned i;
    for (i = 0; i < 60; ++i) {
        a[i] = (uint16_t) (i * 2741u + 17u);
        b[i] = (uint16_t) (i * 40503u ^ 0x5A5Au);
    }
    blend (c, a, b, 60, 0x2468u, 0x0F0Fu);
    if (fold (c, 60, 0) != 0x6F82u) return 1;
    if (total (b, 50, 0x1111u) != 0x0049261DUL) return 2;
    if (twice (6, 3) != 0x02C76E9EUL) return 3;
    if (fold (a, 60, 9) != 0x06D0u) return 4;
    return 42;
}
