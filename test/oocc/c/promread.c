/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#114 (A2), PushRead: a word kept in r4-r7, pushed and read back from the stack before it is pulled (a near
** pointer added to an index, or stored through), is read where it is; the operands on the stack below it come 2
** nearer. The loops: a byte through two tables stored through a pointer pushed over the work, with r4-r7 full and
** two arguments left on the stack read inside (MEDIUM's column, as One Off Doom's renderer has it); a pointer read
** through then stepped; stores through a pointer at an index computed with a call between its push and its read
** (not folded: a call reads the stack); and two tables read through each other. The figures are the host C
** compiler's, from this file built there. Each check returns its own number; all pass: 42. expect: 42 */

#include <stdint.h>

static uint8_t tab1[128], tab2[256], out[512];
static uint16_t wtab[64];

/* two tables, the index from a long's high word, r4-r7 full: arguments left on the stack read inside */
void lookup (uint8_t* to, const uint8_t* t1, const uint8_t* t2, uint16_t n, uint32_t pos, uint32_t step,
             uint16_t pitch, uint16_t bias)
{
    while (n--) {
        *to = (uint8_t) (t2[t1[(uint16_t) (pos >> 16) & 127]] + bias + n);
        to += pitch;
        pos += step;
    }
}

/* a pointer read through then stepped */
uint16_t walk (const uint16_t* p, const uint8_t* idx, uint16_t n)
{
    uint16_t s = 0;
    while (n--) {
        s = (uint16_t) (s + p[*idx++ & 63]);
        s = (uint16_t) (s << 1 | s >> 15);
    }
    return s;
}

/* stores through a pointer at an index pushed over it */
void scatter (uint8_t* base, const uint8_t* from, uint16_t n, uint16_t mul)
{
    uint16_t i;
    for (i = 0; i < n; ++i) {
        base[(uint16_t) (i * mul) & 511] = (uint8_t) (from[i & 127] + i);
    }
}

/* a pointer pushed and read, then used again after its pull */
uint16_t pairs (const uint8_t* a, const uint8_t* b, uint16_t n)
{
    uint16_t s = 1;
    while (n--) {
        s = (uint16_t) (s * 3u + a[b[n] & 127] + b[a[n & 127]]);
    }
    return s;
}

static uint16_t hash8 (const uint8_t* p, unsigned n)
{
    uint16_t h = 0;
    while (n--) {
        h = (uint16_t) ((h << 3 | h >> 13) ^ *p++);
    }
    return h;
}

int main (void)
{
    unsigned i;
    for (i = 0; i < 128; ++i) {
        tab1[i] = (uint8_t) (i * 73u + 5u);
    }
    for (i = 0; i < 256; ++i) {
        tab2[i] = (uint8_t) (i ^ 0xA5u ^ (i >> 2));
    }
    for (i = 0; i < 64; ++i) {
        wtab[i] = (uint16_t) (i * 1021u + 3u);
    }
    lookup (out, tab1, tab2, 100, 0x00123456UL, 0x00018000UL, 5, 0x1234u);
    if (hash8 (out, 512) != 0xE936u) return 1;
    if (walk (wtab, tab2, 200) != 0x24D1u) return 2;
    scatter (out, tab1, 300, 7);
    if (hash8 (out, 512) != 0xCEDBu) return 3;
    if (pairs (tab1, tab2, 256) != 0x6BC1u) return 4;
    return 42;
}
