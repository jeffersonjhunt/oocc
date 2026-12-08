/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 2), the large data model: p[k] and *(p + k) with a
** constant k not negative read and write through [r0],y with Y = k, which adds across all 24 bits; an object never
** crosses a bank nor includes a bank's last byte (spec/abi-65816.md 9.3), so it is the same byte as p + k. Objects
** ending at a bank's second-last byte, one in bank 2 (the data bank: test/oocc/large/large.cfg puts static data
** there, from $021000, so its top is free) and one in bank 3, are read and written at constant subscripts up to
** their last byte, from their start and from one past their end ($xxFFFF, negative subscripts, added on the low
** word), as chars, ints and longs; &p[k] keeps the bank. Each check returns its own number; all pass: 42.
** Seen to fail, plain and -O, against compilers broken in a scratch copy (plans/r0-pointer.md, progress): a
** negative constant subscript kept as the offset, wrapped to 16 bits (3, the bank 2 object's end), and an element
** read through DBR, (r0),y, not [r0],y (22, the bank 3 object's first read).
** expect: 42 */

#define B2 ((unsigned char *) 0x02FFF0L)    /* 15 bytes, to $02FFFE */
#define B3 ((unsigned char *) 0x03FFF0L)    /* 15 bytes, to $03FFFE */
#define N 15

static int bank(const void *p) { return (int) ((unsigned long) p >> 16); }
static unsigned low(const void *p) { return (unsigned) (unsigned long) p; }

static int rd(const unsigned char *p) { return p[0] + p[7] + p[14]; }
static int rdplus(const unsigned char *p) { return *(p + 14) + *(p + 13); }
static int rdend(const unsigned char *e) { return e[-1] + e[-15]; }
static unsigned rdw(const unsigned char *p) { return *(const unsigned *) &p[13]; }
static unsigned rdi(const unsigned *p) { return p[6]; }
static unsigned long rdl(const unsigned long *p) { return p[2]; }
static void wr(unsigned char *p, int v) { p[14] = (unsigned char) v; p[13] += (unsigned char) v; p[12]++; }
static void wri(unsigned *p, unsigned v) { p[6] = v; }
static void wrl(unsigned long *p, unsigned long v) { p[2] = v; }
static unsigned char *addr(unsigned char *p) { return &p[14]; }

static int edge(unsigned char *p, int base)
{
    unsigned char *e = p + N;
    int i;
    for (i = 0; i < N; ++i) p[i] = (unsigned char) (base + i);
    if (bank (e) != bank (p) || low (e) != 0xFFFF) return 1;
    if (rd (p) != 3 * base + 21) return 2;
    if (rdend (e) != 2 * base + 14) return 3;
    if (rdplus (p) != 2 * base + 27) return 4;
    if (rdw (p) != (unsigned) ((base + 13) | ((base + 14) << 8))) return 5;
    wr (p, 0x40);
    if (p[14] != 0x40 || p[13] != (unsigned char) (base + 13 + 0x40) || p[12] != base + 13 || p[11] != base + 11)
        return 6;
    if (addr (p) != p + 14 || bank (addr (p)) != bank (p) || *addr (p) != 0x40) return 7;
    /* ints and longs ending at the last byte: 15 bytes from $xxFFF0, the int at $xxFFFC, the long at $xxFFF8 */
    wri ((unsigned *) p, 0xBEEF);
    if (rdi ((unsigned *) p) != 0xBEEF || p[12] != 0xEF || p[13] != 0xBE || p[14] != 0x40) return 8;
    wrl ((unsigned long *) (p + 3), 0x11223344UL);
    if (rdl ((unsigned long *) (p + 3)) != 0x11223344UL || p[11] != 0x44 || p[14] != 0x11) return 9;
    return 0;
}

int main(void)
{
    int r;
    /* bytes just past each bank's object and below the next bank's start, as they would be read by a bad bank */
    *(unsigned char *) 0x030000L = 0xA5;
    *(unsigned char *) 0x040000L = 0xA5;
    r = edge (B2, 10);
    if (r) return r;
    r = edge (B3, 30);
    if (r) return r + 20;
    return 42;
}
