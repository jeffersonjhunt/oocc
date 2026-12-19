/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* bench: a textured column drawn through a colour map (oocc#108), written for oocc from the description in One Off
** Doom's work packet: a renderer's innermost loop, a pixel a row. Each row reads a texel from a 128-byte source at
** a 16.16 fixed-point position, maps it through a 256-byte table, stores it, steps the destination by a row (16
** bytes) and the position by a fixed step. 64 columns of 168 rows, four frames of 16; it prints a checksum of the frames. The same
** source built by the host's C compiler prints the same (bench.py checks it): the results are the host's arithmetic.
*/

#include <stdint.h>
#include <stdio.h>

#define ROWS    168
#define PITCH   16
#define COLUMNS 64

static uint8_t texture[128];
static uint8_t shade[256];
static uint8_t frame[ROWS * PITCH];

void column (uint8_t *to, const uint8_t *tex, const uint8_t *map, uint16_t rows, int32_t pos, int32_t step)
{
    while (rows--) {
        *to = map[tex[(pos >> 16) & 127]];
        to += PITCH;
        pos += step;
    }
}

static uint16_t seed = 0x2B1D;

static uint16_t next (void)
{
    /* xorshift: no multiply, which would weigh in the figures */
    seed ^= (uint16_t) (seed << 7);
    seed ^= (uint16_t) (seed >> 9);
    seed ^= (uint16_t) (seed << 8);
    return seed;
}

int main (void)
{
    unsigned i, c;
    uint16_t sum = 0, mix = 0;

    for (i = 0; i < 128; ++i) {
        texture[i] = (uint8_t) (next () >> 8);
    }
    for (i = 0; i < 256; ++i) {
        shade[i] = (uint8_t) (255 - i) ^ (uint8_t) (next () & 7);
    }
    for (c = 0; c < COLUMNS; ++c) {
        /* a position anywhere in the texture's 128 rows (negative too), a step from 1/16 of a row to 3 rows and
        ** back, as a column near and far
        */
        int32_t pos = ((int32_t) next () << 7) - 0x400000L;
        int32_t step = 0x1000L + (int32_t) (next () % 0x30000u);
        column (frame + (c & (PITCH - 1)), texture, shade, ROWS, pos, (c & 16)? -step : step);
        if ((c & (PITCH - 1)) == PITCH - 1) {
            /* the frame drawn whole: its checksum */
            for (i = 0; i < ROWS * PITCH; ++i) {
                sum = (uint16_t) (sum + frame[i]);
                mix = (uint16_t) ((mix << 1 | mix >> 15) ^ frame[i]);
            }
        }
    }
    printf ("column: %u pixels, sum %04X, mix %04X\n", ROWS * COLUMNS, (unsigned) sum, (unsigned) mix);
    return 0;
}
