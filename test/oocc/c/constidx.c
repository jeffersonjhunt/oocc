/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 2): p[k] and *(p + k) with a constant k not negative keep
** k as the element's offset, read and written by Y (ldy #k; lda [r0],y in the large model, lda a:$k,y in the
** small), not added to the pointer; a negative k, and an element that is an array, are added as before; &p[k] is
** p plus k on the low word in the large model. Each kind of element (char, int, long, a struct and its members)
** is read, written, compound-assigned, incremented and its address taken at offsets up to the object's last
** byte, through pointers to its start and to its end (negative subscripts), with a guard byte after the object
** that must not change. Each check returns its own number; all pass: 42.
** Seen to fail, plain and -O, both models, against compilers broken in a scratch copy (plans/r0-pointer.md,
** progress): a negative constant subscript kept as the offset, wrapped to 16 bits (5), and the constant kept
** unscaled (2).
** expect: 42 */

struct rec {
    int a;
    unsigned char c;
    long l;
};

static struct {
    unsigned char b[16];
    unsigned char guard;
} cb;
static struct {
    int w[8];
    unsigned char guard;
} iw;
static struct {
    long l[4];
    unsigned char guard;
} ll;
static struct {
    struct rec r[3];
    unsigned char guard;
} rr;
static unsigned char grid[3][5];

static int rdc(const unsigned char *p) { return p[0] + p[1] + p[15]; }
static int rdi(const int *p) { return p[0] + p[3] + p[7]; }
static long rdl(const long *p) { return p[3] - p[1]; }
static int rdend(const unsigned char *e) { return e[-1] + e[-16]; }
static int rdplus(const unsigned char *p) { return *(p + 15) + *(p + 2); }
static int rdminus(const unsigned char *e) { return *(e - 1); }
static void wrc(unsigned char *p, int v) { p[15] = (unsigned char) v; p[14] = (unsigned char) (v + 1); }
static void wri(int *p, int v) { p[7] = v; p[6] += v; p[5]++; }
static void wrl(long *p, long v) { p[3] = v; p[2] += v; }
static int rdrec(const struct rec *p) { return p[2].a + p[2].c + (int) p[1].l; }
static void wrrec(struct rec *p) { p[2].c = 0x5A; p[2].l = 0x12345678L; p[2].a -= 3; }
static unsigned char *addr(unsigned char *p) { return &p[15]; }
static int *addri(int *p) { return &p[7]; }
static int rdrow(unsigned char (*g)[5]) { return g[2][4] + g[1][0]; }

int main(void)
{
    int i;
    unsigned char *e;

    for (i = 0; i < 16; ++i) cb.b[i] = (unsigned char) (i + 1);
    cb.guard = 0xEE;
    for (i = 0; i < 8; ++i) iw.w[i] = i * 100;
    iw.guard = 0xEE;
    for (i = 0; i < 4; ++i) ll.l[i] = 0x10000L * i + i;
    ll.guard = 0xEE;
    for (i = 0; i < 3; ++i) { rr.r[i].a = i * 7; rr.r[i].c = (unsigned char) i; rr.r[i].l = 0x20000L + i; }
    rr.guard = 0xEE;
    for (i = 0; i < 15; ++i) grid[i / 5][i % 5] = (unsigned char) i;

    /* reads, to the last byte */
    if (rdc (cb.b) != 1 + 2 + 16) return 1;
    if (rdi (iw.w) != 0 + 300 + 700) return 2;
    if (rdl (ll.l) != 0x20002L) return 3;
    if (rdplus (cb.b) != 16 + 3) return 4;
    /* through a pointer to one past the end: negative subscripts */
    e = cb.b + 16;
    if (rdend (e) != 16 + 1) return 5;
    if (rdminus (e) != 16) return 6;
    /* writes at the last byte, the guard after it untouched */
    wrc (cb.b, 0x80);
    if (cb.b[15] != 0x80 || cb.b[14] != 0x81 || cb.b[13] != 14 || cb.guard != 0xEE) return 7;
    wri (iw.w, 5);
    if (iw.w[7] != 5 || iw.w[6] != 605 || iw.w[5] != 501 || iw.w[4] != 400 || iw.guard != 0xEE) return 8;
    wrl (ll.l, 0x10000001L);
    if (ll.l[3] != 0x10000001L || ll.l[2] != 0x10020003L || ll.l[1] != 0x10001L || ll.guard != 0xEE) return 9;
    /* a struct's elements and members */
    if (rdrec (rr.r) != 14 + 2 + 1) return 10;
    wrrec (rr.r);
    if (rr.r[2].c != 0x5A || rr.r[2].l != 0x12345678L || rr.r[2].a != 11 || rr.r[1].a != 7 ||
        rr.guard != 0xEE) return 11;
    /* an element's address */
    if (addr (cb.b) != &cb.b[15] || *addr (cb.b) != 0x80 || addr (cb.b) + 1 != (unsigned char *) &cb.guard)
        return 12;
    if (addri (iw.w) != iw.w + 7 || *addri (iw.w) != 5) return 13;
    /* an element that is an array */
    if (rdrow (grid) != 14 + 5) return 14;
    return 42;
}
