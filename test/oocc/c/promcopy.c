/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#114 (A2), PromoteSlots' gain: a pointer read, pushed and pulled into r0-r3 for each store through it (a far
** pointer's store in LARGE) counts as a copy into r0-r3, so a loop's destination is kept in r4-r7 beside the
** pointers it reads from. The loops: a byte through a texture and a map at a 16.16 position, stored a row apart
** (one byte, then a word, as a renderer's column is drawn), and a word copied with its sum kept in a long. The
** destination is read back after each loop, and the arguments the loops changed must be as the caller left them.
** The figures are the host C compiler's, from this file built there. Each check returns its own number; all pass:
** 42. expect: 42 */

#include <stdint.h>

static uint8_t tex[64];
static uint8_t map[256];
static uint8_t frame[100 * 8];
static uint16_t words[100 * 8];

void column (uint8_t* to, const uint8_t* src, const uint8_t* cmap, uint16_t rows, int32_t pos, int32_t step)
{
    while (rows--) {
        *to = cmap[src[(pos >> 16) & 63]];
        to += 8;
        pos += step;
    }
}

void column16 (uint16_t* to, const uint8_t* src, const uint8_t* cmap, uint16_t rows, int32_t pos, int32_t step)
{
    while (rows--) {
        *to = (uint16_t) (cmap[src[(pos >> 16) & 63]] * 257u);
        to += 8;
        pos += step;
    }
}

uint32_t copysum (uint16_t* to, const uint16_t* from, unsigned n)
{
    uint32_t sum = 0;
    while (n--) {
        sum += *from;
        *to++ = *from++;
    }
    return sum;
}

static uint16_t hash8 (const uint8_t* p, unsigned n)
{
    uint16_t h = 0;
    while (n--) {
        h = (uint16_t) ((h << 3 | h >> 13) ^ *p++);
    }
    return h;
}

static uint16_t hash16 (const uint16_t* p, unsigned n)
{
    uint16_t h = 0;
    while (n--) {
        h = (uint16_t) ((h << 5 | h >> 11) ^ *p++);
    }
    return h;
}

int main (void)
{
    unsigned i, c;
    uint16_t h;
    for (i = 0; i < 64; ++i) {
        tex[i] = (uint8_t) (i * 37 + 11);
    }
    for (i = 0; i < 256; ++i) {
        map[i] = (uint8_t) ((255 - i) ^ (i >> 3));
    }
    for (c = 0; c < 8; ++c) {
        column (frame + c, tex, map, 100, (int32_t) c * 0x9000L - 0x200000L, (c & 1)? -0x14000L : 0x6800L);
    }
    h = hash8 (frame, sizeof (frame));
    if (h != 0x51CBu) return 1;
    for (c = 0; c < 8; ++c) {
        column16 (words + c, tex, map, 100, (int32_t) c * 0x11000L, 0x3000L + (int32_t) c * 0x800L);
    }
    h = hash16 (words, 800);
    if (h != 0x1111u) return 2;
    if (copysum (words + 400, words, 400) != 0x00C7629CUL) return 3;
    if (hash16 (words + 400, 400) != hash16 (words, 400)) return 4;
    return 42;
}
