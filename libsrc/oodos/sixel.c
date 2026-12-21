/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 143): <sixel.h>'s encoder, sixel_write and the pieces it
** is made of. Our own, written from the format's meaning: a band is six rows,
** a sixel character ('?' + 0-63) a column of them, the top row in bit 0.
**
** For each band: one pass over its pixels notes each colour in it, the
** first and last column it is in, and the order the colours came in. Then
** each colour's run, after a $ (back to the band's left) for all but the
** first: # and the colour's register, the columns before its first as one
** repeat of '?', then its sixels from its first column to its last, a run
** of the same sixel as ! n and the sixel when that is shorter. A - ends each
** band but the last. The output goes through a buffer of its own, written
** with fwrite when it fills, so a stream that isn't buffered (the console)
** takes a few writes, not one a byte.
*/

#include <errno.h>
#include <stdio.h>
#include <sixel.h>

#define BAND            6

static FILE* out_f;
static unsigned out_n;
static unsigned char out_b[256];

/* The colours in the band: whether each is (a flag), its first and last
** column, and the order they came in
*/
static unsigned char used[SIXEL_MAXCOLORS];
static unsigned first[SIXEL_MAXCOLORS];
static unsigned last[SIXEL_MAXCOLORS];
static unsigned char order[SIXEL_MAXCOLORS];

static void flush (void)
{
    if (out_n) {
        fwrite (out_b, 1, out_n, out_f);
        out_n = 0;
    }
}

static void put (unsigned char c)
{
    if (out_n == sizeof out_b) {
        flush ();
    }
    out_b[out_n++] = c;
}

/* n in decimal */
static void num (unsigned n)
{
    unsigned char d[5];
    unsigned char i = 0;

    do {
        d[i++] = (unsigned char) ('0' + n % 10);
        n /= 10;
    } while (n);
    while (i) {
        put (d[--i]);
    }
}

/* A run of n of the sixel c: ! n c, or c n times where that is no longer */
static void run (unsigned char c, unsigned n)
{
    if (n > 3) {
        put ('!');
        num (n);
        put (c);
    } else {
        while (n--) {
            put (c);
        }
    }
}

/* An 8-bit value as a percent, to the nearest */
static unsigned pct (unsigned char v)
{
    return ((unsigned) v * 100u + 127u) / 255u;
}

int sixel_begin (struct sixel* s, FILE* f, unsigned width, unsigned height,
                 const unsigned char* palette, unsigned ncolors)
{
    unsigned i;

    if (width == 0 || height == 0 || ncolors == 0 || ncolors > SIXEL_MAXCOLORS) {
        errno = EINVAL;
        return -1;
    }
    s->f = f;
    s->width = width;
    s->height = height;
    s->ncolors = ncolors;
    s->row = 0;
    out_f = f;
    out_n = 0;
    /* ESC P 0 ; 1 q: P2 1, the pixels no sixel sets left as they were */
    put (0x1B);
    put ('P');
    put ('0');
    put (';');
    put ('1');
    put ('q');
    /* The raster attributes: square pixels, the image's size */
    put ('"');
    put ('1');
    put (';');
    put ('1');
    put (';');
    num (width);
    put (';');
    num (height);
    for (i = 0; i < ncolors; ++i, palette += 3) {
        put ('#');
        num (i);
        put (';');
        put ('2');
        put (';');
        num (pct (palette[0]));
        put (';');
        num (pct (palette[1]));
        put (';');
        num (pct (palette[2]));
    }
    flush ();
    return ferror (f) ? -1 : 0;
}

/* One band of n rows (1-6), its first at p, the rows w apart */
static void band (const unsigned char* p, unsigned w, unsigned char n)
{
    const unsigned char* r;
    unsigned x, k;
    unsigned w2 = w + w, w3 = w2 + w, w4 = w3 + w, w5 = w4 + w;
    unsigned char nc = 0, i, c, bits, prev;

    /* The colours in it */
    for (r = p, i = 0; i < n; ++i, r += w) {
        for (x = 0; x < w; ++x) {
            c = r[x];
            if (!used[c]) {
                used[c] = 1;
                first[c] = x;
                last[c] = x;
                order[nc++] = c;
            } else {
                if (x < first[c]) {
                    first[c] = x;
                }
                if (x > last[c]) {
                    last[c] = x;
                }
            }
        }
    }
    /* Each colour's run (nc 0 is 256: a band can have every colour) */
    i = 0;
    do {
        c = order[i];
        used[c] = 0;
        if (i) {
            put ('$');
        }
        put ('#');
        num (c);
        if (first[c]) {
            run ('?', first[c]);
        }
        prev = 0;
        k = 0;
        for (x = first[c]; ; ++x) {
            bits = 0;
            r = p + x;
            switch (n) {
            case 6: if (r[w5] == c) bits |= 0x20;
            case 5: if (r[w4] == c) bits |= 0x10;
            case 4: if (r[w3] == c) bits |= 0x08;
            case 3: if (r[w2] == c) bits |= 0x04;
            case 2: if (r[w] == c) bits |= 0x02;
            default: if (r[0] == c) bits |= 0x01;
            }
            bits += '?';
            if (bits != prev) {
                if (k) {
                    run (prev, k);
                }
                prev = bits;
                k = 0;
            }
            ++k;
            if (x == last[c]) {
                break;
            }
        }
        run (prev, k);
    } while (++i != nc);
}

int sixel_rows (struct sixel* s, const unsigned char* pixels, unsigned nrows)
{
    unsigned char n;

    if (nrows > s->height - s->row || (nrows % BAND && nrows != s->height - s->row)) {
        errno = EINVAL;
        return -1;
    }
    out_f = s->f;
    out_n = 0;
    while (nrows) {
        n = nrows < BAND ? (unsigned char) nrows : BAND;
        if (s->row) {
            put ('-');
        }
        band (pixels, s->width, n);
        pixels += (unsigned) n * s->width;
        s->row += n;
        nrows -= n;
    }
    flush ();
    return ferror (s->f) ? -1 : 0;
}

int sixel_end (struct sixel* s)
{
    out_f = s->f;
    out_n = 0;
    put (0x1B);
    put ('\\');
    flush ();
    return fflush (s->f) || ferror (s->f) ? -1 : 0;
}

int sixel_write (FILE* f, const unsigned char* pixels, unsigned width, unsigned height,
                 const unsigned char* palette, unsigned ncolors)
{
    struct sixel s;

    if (width && height && (unsigned long) width * height > 0xFFFFu) {
        errno = EINVAL;
        return -1;
    }
    if (sixel_begin (&s, f, width, height, palette, ncolors) ||
        sixel_rows (&s, pixels, height)) {
        return -1;
    }
    return sixel_end (&s);
}
