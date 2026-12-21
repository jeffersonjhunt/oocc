/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 143: SIXEL.816, <sixel.h>'s test program (test/oodos/sixel.sh).
**
**   SIXEL file     each image below as NAME.SIX (sixel_write's string) and NAME.IDX (the image as given: "IDX1",
**                  the width, height and colours, 16 bits each, the palette, then the pixels), in the current folder,
**                  for the host's decoder (test/oodos/sixcheck.py decode)
**   SIXEL show     the screen cleared, COLORS drawn at its top left by printing it to stdout, then "sixel: shown"
**                  (on the main screen's terminal: test/oodos/sixcheck.py layer)
**
** The images:
**   COLORS  67 x 41, all 256 colours, a palette of percents (each colour exactly as sixel carries it): runs, noise
**           and every index, so bands, repeats and the registers are all used; 41 rows end in a band of 5
**   TINY    1 x 1, one colour
**   TALL    1 x 7, two colours: a band of 6 and one of 1
**   BIG     320 x 216, 16 colours, 69,120 bytes, more than a bank: given to sixel_rows in pieces of 36 rows
**   Q444    96 x 64 RGB444, 256 different colours, through the quantizer to 256: each pixel must keep its colour
**   Q888    128 x 48 RGB888 gradients, through the quantizer to 32 colours
*/

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sixel.h>

static unsigned char pal[SIXEL_MAXCOLORS * 3];
static unsigned long seed;

static unsigned rnd (void)
{
    seed = seed * 1103515245ul + 12345ul;
    return (unsigned) (seed >> 16) & 0x7FFF;
}

static void fail (const char* what)
{
    printf ("sixel: FAIL: %s (errno %d)\n", what, errno);
    exit (1);
}

static void* get (unsigned n)
{
    void* p = malloc (n);
    if (!p) {
        fail ("malloc");
    }
    return p;
}

/* The IDX file's head and palette */
static FILE* idx_open (const char* name, unsigned w, unsigned h, unsigned n)
{
    char path[16];
    unsigned char b[10];
    FILE* f;

    sprintf (path, "%s.IDX", name);
    f = fopen (path, "wb");
    if (!f) {
        fail (path);
    }
    memcpy (b, "IDX1", 4);
    b[4] = (unsigned char) w;
    b[5] = (unsigned char) (w >> 8);
    b[6] = (unsigned char) h;
    b[7] = (unsigned char) (h >> 8);
    b[8] = (unsigned char) n;
    b[9] = (unsigned char) (n >> 8);
    if (fwrite (b, 1, 10, f) != 10 || fwrite (pal, 3, n, f) != n) {
        fail (path);
    }
    return f;
}

static FILE* six_open (const char* name)
{
    char path[16];
    FILE* f;

    sprintf (path, "%s.SIX", name);
    f = fopen (path, "wb");
    if (!f) {
        fail (path);
    }
    return f;
}

static void close_both (FILE* six, FILE* idx, const char* name)
{
    if (fclose (six) || fclose (idx)) {
        fail (name);
    }
}

/* An image in one piece: NAME.SIX by sixel_write, and NAME.IDX */
static void one (const char* name, const unsigned char* px, unsigned w, unsigned h, unsigned n)
{
    FILE* six = six_open (name);
    FILE* idx = idx_open (name, w, h, n);

    if (sixel_write (six, px, w, h, pal, n)) {
        fail (name);
    }
    if (fwrite (px, w, h, idx) != h) {
        fail (name);
    }
    close_both (six, idx, name);
    printf ("sixel: %s, %u x %u, %u colours\n", name, w, h, n);
}

/* COLORS: its palette, percents (p x 255 + 50) / 100, and its pixels */
static void colors (unsigned char* px)
{
    unsigned i, x, y;

    for (i = 0; i < 256; ++i) {
        pal[i * 3] = (unsigned char) (((i * 37u) % 101u * 255u + 50u) / 100u);
        pal[i * 3 + 1] = (unsigned char) (((i * 53u + 7u) % 101u * 255u + 50u) / 100u);
        pal[i * 3 + 2] = (unsigned char) (((i * 71u + 13u) % 101u * 255u + 50u) / 100u);
    }
    seed = 143;
    for (y = 0; y < 41; ++y) {
        for (x = 0; x < 67; ++x) {
            px[y * 67 + x] = (unsigned char) (y < 12 ? x / 4 + (y / 6) * 20
                                              : y < 24 ? rnd ()
                                              : x + 67 * (y - 24));
        }
    }
}

static void big (void)
{
    struct sixel s;
    unsigned char* px = get (320u * 36u);
    FILE* six = six_open ("BIG");
    FILE* idx;
    unsigned i, x, y, y0;

    for (i = 0; i < 16; ++i) {
        pal[i * 3] = (unsigned char) (i * 17);
        pal[i * 3 + 1] = (unsigned char) (255 - i * 16);
        pal[i * 3 + 2] = (unsigned char) ((i * 5 % 16) * 17);
    }
    idx = idx_open ("BIG", 320, 216, 16);
    if (sixel_begin (&s, six, 320, 216, pal, 16)) {
        fail ("BIG: sixel_begin");
    }
    for (y0 = 0; y0 < 216; y0 += 36) {
        for (y = 0; y < 36; ++y) {
            for (x = 0; x < 320; ++x) {
                px[y * 320 + x] = (unsigned char) (((x / 20) ^ ((y0 + y) / 27) ^ ((x + y0 + y) / 64)) & 15);
            }
        }
        if (sixel_rows (&s, px, 36)) {
            fail ("BIG: sixel_rows");
        }
        if (fwrite (px, 320, 36, idx) != 36) {
            fail ("BIG.IDX");
        }
    }
    if (sixel_end (&s)) {
        fail ("BIG: sixel_end");
    }
    close_both (six, idx, "BIG");
    free (px);
    printf ("sixel: BIG, 320 x 216, 16 colours, in 6 pieces of 36 rows\n");
}

static void q444 (struct sixel_quant* q)
{
    uint16_t* rgb = get (96u * 64u * 2u);
    unsigned char* px = get (96u * 64u);
    unsigned i, x, y, n;

    for (y = 0; y < 64; ++y) {
        for (x = 0; x < 96; ++x) {
            unsigned r = x / 6, g = y / 4;
            rgb[y * 96 + x] = (uint16_t) (r << 8 | g << 4 | ((r ^ g) & 15) | 0xF000u);
        }
    }
    sixel_quant_start (q);
    for (y = 0; y < 64; y += 16) {
        sixel_quant_add444 (q, rgb + y * 96, 96u * 16u);
    }
    n = sixel_quant_palette (q, pal, 256);
    for (y = 0; y < 64; y += 16) {
        sixel_quant_map444 (q, rgb + y * 96, px + y * 96, 96u * 16u);
    }
    for (i = 0; i < 96u * 64u; ++i) {
        const unsigned char* c = pal + px[i] * 3;
        if (c[0] != (rgb[i] >> 8 & 15) * 17 || c[1] != (rgb[i] >> 4 & 15) * 17 || c[2] != (rgb[i] & 15) * 17) {
            printf ("sixel: FAIL: Q444's pixel %u, $%03X, is colour %u\n", i, rgb[i] & 0xFFF, px[i]);
            exit (1);
        }
    }
    printf ("sixel: Q444: %u colours, each pixel its own\n", n);
    free (rgb);
    one ("Q444", px, 96, 64, n);
    free (px);
}

static void q888 (struct sixel_quant* q)
{
    unsigned char* rgb = get (128u * 48u * 3u);
    unsigned char* px = get (128u * 48u);
    unsigned char* p = rgb;
    unsigned x, y, n;

    for (y = 0; y < 48; ++y) {
        for (x = 0; x < 128; ++x) {
            *p++ = (unsigned char) (x * 2);
            *p++ = (unsigned char) (y * 5);
            *p++ = (unsigned char) ((x + y * 3) & 255);
        }
    }
    sixel_quant_start (q);
    sixel_quant_add888 (q, rgb, 128u * 48u);
    n = sixel_quant_palette (q, pal, 32);
    sixel_quant_map888 (q, rgb, px, 128u * 48u);
    free (rgb);
    one ("Q888", px, 128, 48, n);
    free (px);
}

int main (int argc, char** argv)
{
    static unsigned char px[67 * 41];
    struct sixel_quant* q;

    if (argc == 2 && strcmp (argv[1], "show") == 0) {
        colors (px);
        fputs ("\x1B[2J\x1B[H", stdout);
        if (sixel_write (stdout, px, 67, 41, pal, 256)) {
            fail ("sixel_write to stdout");
        }
        puts ("sixel: shown");
        return 0;
    }
    if (argc != 2 || strcmp (argv[1], "file") != 0) {
        puts ("usage: SIXEL file | show");
        return 2;
    }
    colors (px);
    one ("COLORS", px, 67, 41, 256);
    pal[0] = 10;
    pal[1] = 200;
    pal[2] = 90;
    px[0] = 0;
    one ("TINY", px, 1, 1, 1);
    pal[3] = 255;
    pal[4] = 0;
    pal[5] = 128;
    memcpy (px, "\0\1\1\0\1\0\1", 7);
    one ("TALL", px, 1, 7, 2);
    big ();
    q = get (sizeof *q);
    q444 (q);
    q888 (q);
    free (q);
    puts ("sixel: files written");
    return 0;
}
