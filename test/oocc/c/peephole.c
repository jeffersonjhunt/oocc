/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(c): the native optimizer's steps (src/cc65/codeopt816.c), by what the code computes; run.sh runs it
** without -O and, in the gate's second run, with it. Each step's pattern and a near miss beside it:
** - a comparison's 0 or 1 branched on (made into branches), and kept where it's used as a value (stored,
**   returned, added, passed, tested twice);
** - a store and its load straight back, where the value then is tested (N/Z needed: a pointer tested by its
**   load alone) and where a call between changes the slot through a pointer;
** - "cmp #0" after a load, branched on Z and on N; and a signed long's low word against 0, where C is read
**   after the branch (its guard isn't seen failing here: the templates reach that "cmp #0" only with C already
**   1, from the high words' subtraction);
** - a table read with an offset made by an AND and shifts (indexed on the table), and through a pointer into a
**   table's middle with a negative index, through a pointer and as a symbol plus a constant (an index past $FFFF
**   would read bank 1);
** - dead transfers and loads, beside live ones (a call's argument is live: put(9), then A loaded again);
** - a load and a store straight back to the same place (a long's shift by 9 or 25);
** - long and short branches across a large function body;
** - (C4(e)) a pointer's high word stored to a pseudo-register through X, "tax ... sta r0; stx r0+2" (the large
**   model's FarGetind), by inline assembly: made "sta r0+2 ... sta r0" where X is dead after, the word stored the
**   one A held at the TAX; kept where X is read after (TXA). Its N/Z guard isn't seen failing here: TAX sets N/Z
**   from the A that the insn before it set them from.
** expect: 42 */
static int calls;
static unsigned farhi, farx;
static void farptr(void)
{
    asm ("lda #$1234");
    asm ("tax");
    asm ("lda #$5678");
    asm ("sta r0");
    asm ("stx r0+2");
    asm ("ldx #$0000");
    asm ("lda r0+2");
    asm ("sta %v", farhi);
    asm ("lda #$4321");
    asm ("tax");
    asm ("lda #$8765");
    asm ("sta r0");
    asm ("stx r0+2");
    asm ("txa");
    asm ("sta %v", farx);
}
static int g(int v) { ++calls; return v; }
static void set(int *p, int v) { *p = v; }
static int last;
static void put(int v) { last = v; }
static int inv(int v) { return !v; }
static long linv(long v) { return v ? 0L : 0x10000L; }
static int sum4(int a, int b, int c, int d) { return a + b + c + d; }
static int txlike(int v, int w)
/* a result stored, then tested, ahead of a call whose arguments are made on the stack (a SEC there sets C):
** the store doesn't set N/Z, so its "cmp #0" stays; liboofs's OOFS_TX ("err = oofs_tx_begin (v); if (!err)") */
{
    int err;
    err = inv(v);
    if (!err) {
        err = sum4(w - 1, w - 2, w - 3, w - 4);
    }
    return err;
}
static int less(int a, int b) { return a < b; }
static unsigned uless(unsigned a, unsigned b) { return a < b; }
static const long tab[16] = { 0, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150 };
static const int itab[8] = { -4, -3, -2, -1, 0, 1, 2, 3 };
static const unsigned char ctab[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
static int cmid(int i) { return (ctab + 8)[i & ~1]; }      /* "and #$FFFE", no shift: may be negative */
static int imid(int i) { return (itab + 4)[i & ~1]; }
static volatile int sink;
static long l0 = 0, l1 = 0x10000L, l2 = 1, l3 = 0x10001L;
static const int *pick(int sel, int other) { return sel ? itab + other : 0; }

static int rel(int a, int b)
/* every relation, signed, as branches: a bit each */
{
    int r = 0;
    if (a == b) r |= 1;
    if (a != b) r |= 2;
    if (a < b)  r |= 4;
    if (a <= b) r |= 8;
    if (a > b)  r |= 16;
    if (a >= b) r |= 32;
    return r;
}

static int urel(unsigned a, unsigned b)
{
    int r = 0;
    if (a == b) r |= 1;
    if (a != b) r |= 2;
    if (a < b)  r |= 4;
    if (a <= b) r |= 8;
    if (a > b)  r |= 16;
    if (a >= b) r |= 32;
    return r;
}

static int lrel(long a, long b)
{
    int r = 0;
    if (a == b) r |= 1;
    if (a != b) r |= 2;
    if (a < b)  r |= 4;
    if (a <= b) r |= 8;
    if (a > b)  r |= 16;
    if (a >= b) r |= 32;
    return r;
}

static int crc(const unsigned char *p, int n)
/* a table read by an offset from an AND and shifts */
{
    long c = 0;
    while (n--) {
        c = (c >> 4) ^ tab[(c ^ *p++) & 15];
    }
    return (int) c;
}

static int big(int x)
/* a body long enough that some branches are long and some short */
{
    int r = 0;
    if (x > 0) {
        r += g(1); r += g(2); r += g(3); r += g(4); r += g(5); r += g(6); r += g(7); r += g(8);
        r += g(9); r += g(10); r += g(11); r += g(12); r += g(13); r += g(14); r += g(15); r += g(16);
        r += g(17); r += g(18); r += g(19); r += g(20); r += g(21); r += g(22); r += g(23); r += g(24);
        if (x > 1) {
            r += g(100);
        } else {
            r -= g(100);
        }
    } else {
        r = -1;
    }
    return r;
}

int main(void)
{
    int a = 3, b = 5, t, n = -2;
    unsigned u = 0, v = 1;
    const int *mid = itab + 4;
    unsigned char bytes[4] = { 1, 2, 3, 250 };

    /* comparisons branched on, every relation */
    if (rel(3, 5) != (2 | 4 | 8)) return 1;
    if (rel(5, 3) != (2 | 16 | 32)) return 2;
    if (rel(4, 4) != (1 | 8 | 32)) return 3;
    if (rel(-32767 - 1, 32767) != (2 | 4 | 8)) return 4;
    if (urel(0, 65535u) != (2 | 4 | 8)) return 5;
    if (urel(65535u, 1) != (2 | 16 | 32)) return 6;
    if (lrel(-1L, 1L) != (2 | 4 | 8)) return 7;
    if (lrel(0x10000L, 0xFFFFL) != (2 | 16 | 32)) return 8;

    /* comparisons used as values */
    t = a < b;
    if (t != 1) return 9;
    if ((a > b) + (a < b) + (a == 3) != 2) return 10;
    if (less(a, b) != 1 || less(b, a) != 0) return 11;
    if (uless(u, v) != 1) return 12;
    if (g(a == b) != 0 || g(a != b) != 1) return 13;
    t = (a < b) && (b < 10);
    if (t != 1) return 14;
    t = (a > b) || (b > 10);
    if (t != 0) return 15;
    while (a < b) ++a;
    if (a != 5) return 16;

    /* a store, its load straight back, the value tested */
    if ((t = g(0)) != 0) return 17;
    if ((t = g(7)) == 0) return 18;
    if (t != 7) return 19;
    t = 4;
    set(&t, 9);
    if (t != 9) return 20;

    /* cmp #0 after a load: on Z, on N, and an unsigned compare with 0 (C matters) */
    t = 0;
    if (t) return 21;
    t = -5;
    if (!(t < 0)) return 22;
    if (u > 0) return 23;
    if (!(v > 0)) return 24;
    if (u >= 1) return 25;

    /* tables: an AND and shifts; a negative index from a table's middle */
    if (crc(bytes, 4) != 11) return 26;           /* worked out on the host */
    if (crc(bytes, 0) != 0) return 27;
    if (tab[(sink = 255, sink) & 15] != 150) return 28;
    if (mid[n] != -2 || mid[-4] != -4 || mid[3] != 3) return 29;
    /* a symbol plus a constant, a negative index; the value then passed on, so Y is seen dead */
    t = (itab + 4)[n];
    put(t);
    if (last != -2) return 33;

    /* an AND whose mask keeps bit 15 (C3(c) review F1): with no shift (a byte table) or one, still negative */
    if (cmid(n) != 7 || cmid(3) != 11 || imid(n) != -2 || imid(-4) != -4) return 51;

    /* a call's argument loaded, its result not used, A loaded again */
    t = 1;
    put(9);
    t = 3;
    if (last != 9 || t != 3) return 34;

    /* a value stored and tested straight after */
    if ((t = g(0)) != 0) return 35;
    if ((t = g(-1)) >= 0) return 36;

    /* a pointer stored and tested straight after: branched on the load's own N/Z, while the flags before it
    ** are the call's pulled argument */
    {
        const int *q;
        q = pick(0, 5);
        if (q) return 37;
        q = pick(1, 0);
        if (!q) return 38;
    }

    /* signed longs against constants with a low word 0: the low word's "cmp #0", branched on Z, then C */
    if (!(l2 > 0) || l0 > 0) return 39;
    if (l1 > 0x10000L || !(l3 > 0x10000L)) return 40;
    if (!(l1 >= 0x10000L) || l2 >= 0x10000L) return 41;
    if (l0 != 0 || l1 == 0 || l2 == 0 || !(l0 == 0)) return 43;   /* a long against 0: "cmp #0" on the low word */
    t = 0;
    /* stored, then compared: the store doesn't set N/Z, and the flags before it are from the callee's pulled
    ** argument, which isn't its result */
    if ((t = inv(0)) == 0) return 44;
    if ((t = inv(3)) != 0) return 45;
    {
        long lt;
        if ((lt = linv(0)) != 0x10000L) return 46;       /* a long stored, then its low word against 0 */
        if ((lt = linv(7)) != 0) return 47;
    }
    if (txlike(0, 10) != 1 || txlike(3, 10) != 30) return 48;

    /* a long shifted by 9 and by 25: a byte move into r1, loaded and stored straight back, then the bit loop */
    if ((l3 << 9) != 0x2000200L || (l3 >> 9) != 0x80L || (-l3 >> 9) != -0x81L) return 49;
    if (((unsigned long) l3 << 25) != 0x2000000UL || (l3 >> 25) != 0 || (-l3 >> 25) != -1L) return 50;

    /* a pointer's high word through X, to r0+2 */
    farptr();
    if (farhi != 0x1234 || farx != 0x4321) return 52;

    /* long and short branches */
    calls = 0;
    if (big(2) != 400 || calls != 25) return 30;
    if (big(1) != 200 || calls != 50) return 31;
    if (big(0) != -1 || calls != 50) return 32;
    return 42;
}
