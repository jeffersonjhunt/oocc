/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 143): <sixel.h>'s quantizer, by median cut, our own. The
** pixels are counted in a histogram of their colours kept to 4 bits each
** (4,096 bins, r << 8 | g << 4 | b). The palette starts as one box around
** every bin counted; then, while there are fewer boxes than colours asked for,
** the box with the most pixels that holds more than one colour is cut in two
** across its longest side, where half its pixels are on each side, and each
** half shrunk to the bins it holds. Each box is a colour: its pixels' mean.
** Integers only: a count is 32 bits, an image up to 4 billion pixels.
*/

#include <string.h>
#include <sixel.h>

#define BIN(r, g, b)    ((unsigned) (r) << 8 | (unsigned) (g) << 4 | (unsigned) (b))

void sixel_quant_start (struct sixel_quant* q)
{
    memset (q->count, 0, sizeof q->count);
    memset (q->mapped, 0, sizeof q->mapped);
    q->ncolors = 0;
}

void sixel_quant_add444 (struct sixel_quant* q, const uint16_t* pixels, unsigned n)
{
    while (n--) {
        ++q->count[*pixels++ & 0x0FFFu];
    }
}

void sixel_quant_add888 (struct sixel_quant* q, const unsigned char* rgb, unsigned n)
{
    while (n--) {
        ++q->count[BIN (rgb[0] >> 4, rgb[1] >> 4, rgb[2] >> 4)];
        rgb += 3;
    }
}

/* Box i shrunk to the bins it holds that have pixels, and its pixels counted */
static void shrink (struct sixel_quant* q, unsigned i)
{
    unsigned char lo[3], hi[3], r, g, b;
    unsigned long n = 0;

    lo[0] = lo[1] = lo[2] = 15;
    hi[0] = hi[1] = hi[2] = 0;
    for (r = q->lo[i][0]; r <= q->hi[i][0]; ++r) {
        for (g = q->lo[i][1]; g <= q->hi[i][1]; ++g) {
            for (b = q->lo[i][2]; b <= q->hi[i][2]; ++b) {
                unsigned long c = q->count[BIN (r, g, b)];
                if (c) {
                    n += c;
                    if (r < lo[0]) lo[0] = r;
                    if (r > hi[0]) hi[0] = r;
                    if (g < lo[1]) lo[1] = g;
                    if (g > hi[1]) hi[1] = g;
                    if (b < lo[2]) lo[2] = b;
                    if (b > hi[2]) hi[2] = b;
                }
            }
        }
    }
    memcpy (q->lo[i], lo, 3);
    memcpy (q->hi[i], hi, 3);
    q->n[i] = n;
}

/* Box i cut across axis a, into i and j */
static void cut (struct sixel_quant* q, unsigned i, unsigned j, unsigned char a)
{
    unsigned long s[16], half, sum;
    unsigned char v[3], c;

    memset (s, 0, sizeof s);
    for (v[0] = q->lo[i][0]; v[0] <= q->hi[i][0]; ++v[0]) {
        for (v[1] = q->lo[i][1]; v[1] <= q->hi[i][1]; ++v[1]) {
            for (v[2] = q->lo[i][2]; v[2] <= q->hi[i][2]; ++v[2]) {
                s[v[a]] += q->count[BIN (v[0], v[1], v[2])];
            }
        }
    }
    /* The first place where half the pixels are at or below it: not the top,
    ** which has pixels (the box is shrunk), so each side has some
    */
    half = (q->n[i] + 1) / 2;
    sum = 0;
    for (c = q->lo[i][a]; c < q->hi[i][a] - 1; ++c) {
        sum += s[c];
        if (sum >= half) {
            break;
        }
    }
    memcpy (q->lo[j], q->lo[i], 3);
    memcpy (q->hi[j], q->hi[i], 3);
    q->hi[i][a] = c;
    q->lo[j][a] = (unsigned char) (c + 1);
    shrink (q, i);
    shrink (q, j);
}

unsigned sixel_quant_palette (struct sixel_quant* q, unsigned char* palette, unsigned maxcolors)
{
    unsigned nb, i, best;
    unsigned long most;
    unsigned char a, w, r, g, b;

    q->ncolors = 0;
    memset (q->mapped, 0, sizeof q->mapped);
    if (maxcolors == 0 || maxcolors > SIXEL_MAXCOLORS) {
        return 0;
    }
    q->lo[0][0] = q->lo[0][1] = q->lo[0][2] = 0;
    q->hi[0][0] = q->hi[0][1] = q->hi[0][2] = 15;
    shrink (q, 0);
    if (q->n[0] == 0) {
        return 0;
    }
    for (nb = 1; nb < maxcolors; ++nb) {
        /* The box with the most pixels that has more than one colour */
        most = 0;
        best = nb;
        for (i = 0; i < nb; ++i) {
            if (q->n[i] > most &&
                (q->lo[i][0] != q->hi[i][0] || q->lo[i][1] != q->hi[i][1] || q->lo[i][2] != q->hi[i][2])) {
                most = q->n[i];
                best = i;
            }
        }
        if (best == nb) {
            break;
        }
        /* Its longest side: red, then green, then blue where they tie */
        a = 0;
        w = q->hi[best][0] - q->lo[best][0];
        if (q->hi[best][1] - q->lo[best][1] > w) {
            a = 1;
            w = q->hi[best][1] - q->lo[best][1];
        }
        if (q->hi[best][2] - q->lo[best][2] > w) {
            a = 2;
        }
        cut (q, best, nb, a);
    }
    /* Each box's colour, its pixels' mean; and its bins' index */
    for (i = 0; i < nb; ++i) {
        unsigned long sr = 0, sg = 0, sb = 0, n = q->n[i], c;
        for (r = q->lo[i][0]; r <= q->hi[i][0]; ++r) {
            for (g = q->lo[i][1]; g <= q->hi[i][1]; ++g) {
                for (b = q->lo[i][2]; b <= q->hi[i][2]; ++b) {
                    unsigned k = BIN (r, g, b);
                    c = q->count[k];
                    sr += c * r;
                    sg += c * g;
                    sb += c * b;
                    q->map[k] = (unsigned char) i;
                    q->mapped[k >> 3] |= (unsigned char) (1 << (k & 7));
                }
            }
        }
        q->pal[i][0] = (unsigned char) ((sr + n / 2) / n);
        q->pal[i][1] = (unsigned char) ((sg + n / 2) / n);
        q->pal[i][2] = (unsigned char) ((sb + n / 2) / n);
        palette[0] = (unsigned char) (q->pal[i][0] * 17);
        palette[1] = (unsigned char) (q->pal[i][1] * 17);
        palette[2] = (unsigned char) (q->pal[i][2] * 17);
        palette += 3;
    }
    q->ncolors = nb;
    return nb;
}

/* Bin k's index: its box's, or for a bin no box holds, the nearest colour's
** (found once, then kept)
*/
static unsigned char index_of (struct sixel_quant* q, unsigned k)
{
    unsigned i, d, bestd = 0xFFFFu;
    int dr, dg, db;
    unsigned char best = 0;

    if (q->mapped[k >> 3] & (1 << (k & 7))) {
        return q->map[k];
    }
    for (i = 0; i < q->ncolors; ++i) {
        dr = (int) (k >> 8) - q->pal[i][0];
        dg = (int) (k >> 4 & 15) - q->pal[i][1];
        db = (int) (k & 15) - q->pal[i][2];
        d = (unsigned) (dr * dr + dg * dg + db * db);
        if (d < bestd) {
            bestd = d;
            best = (unsigned char) i;
        }
    }
    q->map[k] = best;
    q->mapped[k >> 3] |= (unsigned char) (1 << (k & 7));
    return best;
}

void sixel_quant_map444 (struct sixel_quant* q, const uint16_t* pixels, unsigned char* out, unsigned n)
{
    while (n--) {
        *out++ = index_of (q, *pixels++ & 0x0FFFu);
    }
}

void sixel_quant_map888 (struct sixel_quant* q, const unsigned char* rgb, unsigned char* out, unsigned n)
{
    while (n--) {
        *out++ = index_of (q, BIN (rgb[0] >> 4, rgb[1] >> 4, rgb[2] >> 4));
        rgb += 3;
    }
}
