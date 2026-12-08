/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(e): static objects indexed by a computed value in the large data model (plans/c4e-large-speed.md, spec
** 9.3-9.5). An array, or a struct's array member, reached by name is in the data bank (bank 2 here:
** test/oocc/large/large.cfg, DBR set to it), so its element is reached by a 16-bit offset through DBR, and the
** element's address is the offset's low word and the data bank. Arrays of char, int, long, pointers and structs,
** indexed by int, unsigned, char, signed char and long values, read, written, compound-assigned, stepped, copied,
** their elements' addresses taken and read through pointers (the 24-bit path); negative indices from a point in
** the middle, an array plus a constant then indexed, the last element, and offsets past $7FFF in an array of
** 40,000 bytes. Each check returns its own number; all pass: 42.
** Seen to fail, plain and -O, against compilers broken in a scratch copy (plans/c4e-large-speed.md, progress): an
** element's address given bank 0 (8), a load from bank 0 in place of the data bank (1), a store to bank 0 (3), the
** index scaled in 16 bits and then widened as signed (36), an array plus a constant indexed without the constant
** (6), and a long's high word stored through the stack slot at the wrong depth (3). expect: 42 */

#define FAR ((char *) 0x031000L)            /* bank 3: RAM in run816 */

struct rec {
    char c;
    int i;
    unsigned long l;
    int a[3];
};

struct bits {
    unsigned lo : 3;
    unsigned mid : 5;
    unsigned hi : 8;
};

static char ctab[10] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j' };
static int itab[10] = { 100, 101, 102, 103, 104, 105, 106, 107, 108, 109 };
static long ltab[10];
static struct rec rtab[4];
static struct {
    int n;
    long v[5];
} holder;
static struct bits btab[3];
static int m2[3][4];
static char *ptab[3];
static long big[10000];                     /* 40,000 bytes in BSS */
static unsigned char bytes[256];

/* indices the compiler can't see as constants */
static int vi = 3, vneg = -3, vlast = 9, vzero = 0;
static unsigned vu = 7;
static char vc = 2;
static signed char vsc = -4;
static long vl = 5, vlneg = -2;

static int bank(const void *p) { return (int) ((unsigned long) p >> 16); }
static unsigned low(const void *p) { return (unsigned) (unsigned long) p; }

/* through a pointer: the 24-bit path, which takes the bank from the pointer */
static int rdi(const int *p) { return *p; }
static long rdl(const long *p) { return *p; }
static char rdc(const char *p) { return *p; }
static void wri(int *p, int v) { *p = v; }

static int checks(void)
{
    char lbuf[4];
    struct rec r;
    long l;
    int i, j, x;
    unsigned u;

    lbuf[0] = 'L';
    FAR[0] = 'F';
    for (i = 0; i < 10; ++i) {
        ltab[i] = 0x10000L * i + i;
    }

    /* reads, each kind of index, the first and the last element */
    if (ctab[vi] != 'd' || ctab[vu] != 'h' || ctab[vc] != 'c' || ctab[vlast] != 'j' || ctab[vzero] != 'a') return 1;
    if (itab[vi] != 103 || itab[vu] != 107 || itab[vc] != 102 || itab[vlast] != 109 || itab[vl] != 105) return 2;
    if (ltab[vi] != 0x30003L || ltab[vlast] != 0x90009L || ltab[vl] != 0x50005L || ltab[vc] != 0x20002L) return 3;
    if (vi[itab] != 103 || vu[ctab] != 'h') return 4;
    if (!ltab[vi] || ltab[vzero]) return 5;

    /* negative indices from the middle: int, signed char, long */
    if ((itab + 5)[vneg] != 102 || (ctab + 4)[vsc] != 'a' || (ltab + 9)[vlneg] != 0x70007L) return 6;
    if ((itab + 9)[-vlast] != 100 || (ctab + 9)[vlneg] != 'h') return 7;

    /* an array plus a constant, indexed or added to */
    if ((itab + 3)[vi] != 106 || *(itab + 2 + vi) != 105 || (ctab + 1)[vc] != 'd') return 8;
    if (bank (itab + 2 + vi) != 2 || itab + 2 + vi != &itab[5] || ctab + 6 + vzero != &ctab[6]) return 9;

    /* the elements' addresses: the data bank, the offset's low word, read through as pointers */
    if (bank (&itab[vi]) != 2 || bank (&ltab[vlast]) != 2 || bank (ctab + vu) != 2) return 10;
    if (low (&itab[vi]) - low (itab) != 6 || low (&ltab[vlast]) - low (ltab) != 36) return 11;
    if (rdi (&itab[vi]) != 103 || rdl (&ltab[vlast]) != 0x90009L || rdc (ctab + vu) != 'h') return 12;
    if (&itab[vi] != itab + 3 || &ctab[vlast] - ctab != 9 || rdi (&itab[vneg + 5]) != 102) return 13;

    /* stores, of each width, and read back by name and through pointers */
    ctab[vi] = 'D';
    itab[vu] = -7;
    ltab[vc] = 0x12345678L;
    if (ctab[3] != 'D' || itab[7] != -7 || ltab[2] != 0x12345678L) return 14;
    if (rdc (&ctab[3]) != 'D' || rdi (&itab[7]) != -7 || rdl (&ltab[2]) != 0x12345678L) return 15;
    if (ctab[2] != 'c' || ctab[4] != 'e' || itab[6] != 106 || itab[8] != 108 || ltab[1] != 0x10001L) return 16;
    (itab + 5)[vneg] = 202;
    (ltab + 9)[vlneg] = -1L;
    if (itab[2] != 202 || ltab[7] != -1L || ltab[6] != 0x60006L || ltab[8] != 0x80008L) return 17;
    wri (&itab[vlast], 9);
    if (itab[9] != 9) return 18;

    /* compound assignments and steps, with and without the value */
    itab[vi] += 5;
    ltab[vi] -= 0x10004L;
    ctab[vzero] |= 0x80;
    ctab[vu] ^= 0x01;
    if (itab[3] != 108 || ltab[3] != 0x1FFFFL || ctab[0] != (char) 0xE1 || ctab[7] != 'i') return 19;
    ++itab[vi];
    itab[vu]--;
    ++ltab[vi];
    ltab[vc]--;
    if (itab[3] != 109 || itab[7] != -8 || ltab[3] != 0x20000L || ltab[2] != 0x12345677L) return 20;
    x = itab[vi]++;
    l = ltab[vi]--;
    if (x != 109 || itab[3] != 110 || l != 0x20000L || ltab[3] != 0x1FFFFL) return 21;
    x = (itab[vu] += 10);
    l = (ltab[vlast] += 0x10000L);
    if (x != 2 || itab[7] != 2 || l != 0xA0009L || ltab[9] != 0xA0009L) return 22;

    /* a struct array: members, a member array, copies */
    for (i = 0; i < 4; ++i) {
        rtab[i].c = (char) ('p' + i);
        rtab[i].i = i * 11;
        rtab[i].l = 0x7F000000UL + i;
        rtab[i].a[0] = i;
        rtab[i].a[1] = i + 1;
        rtab[i].a[2] = i + 2;
    }
    if (rtab[vi].c != 's' || rtab[vc].i != 22 || rtab[vi].l != 0x7F000003UL || rtab[vc].a[vc] != 4) return 23;
    rtab[vi].l += 0x01000000UL;
    rtab[vc].a[vzero] = -5;
    if (rtab[3].l != 0x80000003UL || rtab[2].a[0] != -5 || rtab[2].a[1] != 3) return 24;
    rtab[vzero] = rtab[vi];
    r = rtab[vc];
    if (rtab[0].c != 's' || rtab[0].l != 0x80000003UL || r.c != 'r' || r.a[0] != -5 || r.a[2] != 4) return 25;
    if (bank (&rtab[vi].a[1]) != 2 || rdi (&rtab[vi].a[1]) != 4 || rdl ((long *) &rtab[vc].l) != 0x7F000002L) return 26;

    /* a struct's array member */
    for (i = 0; i < 5; ++i) {
        holder.v[i] = -i;
    }
    holder.v[vi] = 0x01020304L;
    holder.v[vu - 3] += 2;
    if (holder.v[3] != 0x01020304L || holder.v[4] != -2 || holder.v[2] != -2 || holder.n != 0) return 27;
    if (bank (&holder.v[vi]) != 2 || rdl (&holder.v[vi]) != 0x01020304L) return 28;

    /* bit-fields in an array */
    btab[vc].mid = 21;
    btab[vc].hi = 200;
    btab[vc].lo = 5;
    btab[vi - 2].mid = 3;
    if (btab[2].mid != 21 || btab[2].hi != 200 || btab[2].lo != 5 || btab[1].mid != 3 || btab[1].hi != 0) return 29;
    btab[vc].mid += 7;
    if (btab[vc].mid != 28 || btab[vc].lo != 5) return 30;

    /* two subscripts */
    for (i = 0; i < 3; ++i) {
        for (j = 0; j < 4; ++j) {
            m2[i][j] = i * 10 + j;
        }
    }
    if (m2[vc][vi] != 23 || m2[vc - 1][vzero] != 10) return 31;
    m2[vc][vi] = 99;
    if (m2[2][3] != 99) return 32;

    /* an array of pointers: each element a 24-bit pointer, to bank 2, 3 and 0 */
    ptab[0] = ctab + 1;
    ptab[1] = FAR;
    ptab[2] = lbuf;
    if (*ptab[vzero] != 'b' || *ptab[vzero + 1] != 'F' || *ptab[vc] != 'L' || bank (ptab[vc]) != 0) return 33;
    if (ptab[vc - 1][vzero] != 'F' || bank (ptab[vc - 1]) != 3) return 34;

    /* a literal */
    if ("0123456789"[vi] != '3' || "0123456789"[vlast] != '9') return 35;

    /* 40,000 bytes: offsets past $7FFF, the last element */
    u = 9000;
    big[u] = 0x11223344L;
    big[vlast + 9990] = -9L;
    if (big[9000] != 0x11223344L || big[9999] != -9L || big[8999] != 0 || big[9001] != 0) return 36;
    if (big[u] != 0x11223344L || rdl (&big[u]) != 0x11223344L) return 37;
    if (bank (&big[u]) != 2 || low (&big[u]) - low (big) != 36000U || &big[u] - big != 9000) return 38;
    l = 9999;
    if (big[l] != -9L || bank (big + l) != 2 || (big + 9999)[-(int) u - 999] != 0) return 39;
    big[u] += 0x100;
    if (big[9000] != 0x11223444L) return 40;

    /* a table indexed by a masked value, as liboofs's CRC reads its table */
    for (i = 0; i < 256; ++i) {
        bytes[i] = (unsigned char) (255 - i);
    }
    l = 0x12345678L;
    if (bytes[(l ^ vi) & 0xFF] != 255 - 0x7B || ltab[(l >> 4) & 7] != -1L) return 41;

    return 42;
}

int main(void)
{
    return checks();
}
