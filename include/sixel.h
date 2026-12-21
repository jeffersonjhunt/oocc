/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 143): sixel images from C under OODOS 2.x, for programs
** built with cl65 -t oodos (doc/oodos.md, "Sixel images"). From OODOS 2.14
** the main screen's terminals draw a sixel string a program prints (the OODOS
** 2.x Programmer's Guide, chapter 3, "Sixel images"); this writes one.
**
** An image is indexed: a byte a pixel, an index into a palette of up to 256
** colours, each three bytes, red, green and blue (0-255). sixel_write() writes
** an image held in one piece; sixel_begin(), sixel_rows() and sixel_end()
** write one given in pieces, each within a bank, so an image may be larger
** than a C object can be (one bank). The quantizer, sixel_quant_*, makes a
** palette and the indices for a caller with RGB pixels.
**
** The string is ESC P 0 ; 1 q, the raster attributes (the image's size), the
** colour registers (# n ; 2 ; r ; g ; b, in percent), then the pixels in
** bands of six rows, each colour's sixels in a run with repeats (!), ended by
** ESC \. Every pixel is set, so it shows the same whatever the background.
** No floating point.
**
** The functions return 0, or -1 with errno: EINVAL for a size, a palette or a
** piece outside the limits, or the stream's error when a write failed.
*/

#ifndef _SIXEL_H
#define _SIXEL_H

#include <stdio.h>
#include <stdint.h>

#define SIXEL_MAXCOLORS 256

/* An image being written, from sixel_begin() to sixel_end(): the caller's,
** its fields the library's
*/
struct sixel {
    FILE* f;
    unsigned width;
    unsigned height;
    unsigned ncolors;
    unsigned row;                       /* the rows written so far */
};

int sixel_write (FILE* f, const unsigned char* pixels, unsigned width, unsigned height,
                 const unsigned char* palette, unsigned ncolors);
/* The image of width x height pixels (1-65,535 each way, width x height at
** most a bank: 65,535 bytes), row by row, each pixel an index below ncolors
** (1-256) into palette (ncolors x 3 bytes, RGB), as a sixel string to f
** (stdout: the screen, from OODOS 2.14). An index outside the palette draws
** whatever its colour register holds.
*/

int sixel_begin (struct sixel* s, FILE* f, unsigned width, unsigned height,
                 const unsigned char* palette, unsigned ncolors);
/* The string's start for an image of width x height (1-65,535 each way) with
** that palette, to f; then its rows by sixel_rows(), then sixel_end()
*/

int sixel_rows (struct sixel* s, const unsigned char* pixels, unsigned nrows);
/* The image's next nrows rows (width x nrows bytes, within one bank): a whole
** number of bands, a multiple of 6 rows, but for the image's last piece. More
** rows than the image has left is EINVAL, and nothing is written.
*/

int sixel_end (struct sixel* s);
/* The string's end, ESC \ (written whether or not all the rows came: a
** decoder shows what it was given), and f flushed
*/

/* The quantizer: RGB pixels to a palette of up to 256 colours and indices,
** by median cut on the colours kept to 4 bits each (4,096 of them, what the
** OO-2's screen shows). Two passes over the pixels, each in pieces: every
** piece added, then the palette made, then every piece mapped. An image of at
** most maxcolors different 4-bit colours keeps each of them. The structure is
** about 24 KB: from malloc, or static, not on the stack.
*/
struct sixel_quant {
    unsigned long count[4096];          /* each 4-bit colour's pixels */
    unsigned char map[4096];            /* each colour's index, */
    unsigned char mapped[512];          /*   and whether it has one, a bit each */
    unsigned char lo[SIXEL_MAXCOLORS][3];   /* the boxes: each colour's range */
    unsigned char hi[SIXEL_MAXCOLORS][3];
    unsigned long n[SIXEL_MAXCOLORS];   /*   and its pixels */
    unsigned char pal[SIXEL_MAXCOLORS][3];  /* the palette, 4 bits each */
    unsigned ncolors;
};

void sixel_quant_start (struct sixel_quant* q);
/* Start: no pixels counted */

void sixel_quant_add444 (struct sixel_quant* q, const uint16_t* pixels, unsigned n);
void sixel_quant_add888 (struct sixel_quant* q, const unsigned char* rgb, unsigned n);
/* Count n pixels: RGB444 words ($0RGB, the top 4 bits ignored), or RGB888
** (3 bytes a pixel, R, G, B; each kept to its top 4 bits)
*/

unsigned sixel_quant_palette (struct sixel_quant* q, unsigned char* palette, unsigned maxcolors);
/* The palette for the pixels counted, at most maxcolors (1-256) colours, into
** palette (3 bytes a colour, RGB888, each 4-bit value times 17): how many
** colours, 0 if no pixel was counted (or maxcolors is outside 1-256)
*/

void sixel_quant_map444 (struct sixel_quant* q, const uint16_t* pixels, unsigned char* out, unsigned n);
void sixel_quant_map888 (struct sixel_quant* q, const unsigned char* rgb, unsigned char* out, unsigned n);
/* n pixels' indices into out, after sixel_quant_palette(): each pixel's
** colour's box, or for a colour never counted, the nearest palette colour
*/

#endif
