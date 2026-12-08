/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the upstream fixes (plans/upstream-three.md): a constant index that wraps, folded into an object's
** address. Upstream folds it as it is, past 16 bits ($FFFE as an unsigned index, $FFFFFFFF as an unsigned long),
** and the operand doesn't assemble, or a local's is refused. Natively it is folded modulo 2^16 (expr.c's
** WrapAddrOffs), as a variable index already is (spec/abi-65816.md 9.4, 9.5), so that each constant index here
** reaches the element the same index held in a variable does: read, written, and its address taken, for char,
** int, long and struct elements, static and local, by [], + and -. Each check returns its own number; all pass:
** 42.
** Seen to fail against the compiler before the fix, both models, plain and -O, each function alone: none with a
** constant index built (a static's: "Illegal addressing mode", "Range error" or "Number out of range" from ca65 or
** ld65; a local's: "a local more than 255 bytes from the stack pointer"), but cr5 in the large model, which built
** and took an address in the next bank.
** The review's (plans/upstream-three.md, the owner's answers on the review): ka1-ka4. An address folded below its
** object's start took its bank from ^(sym+offs) in the large model, the bank below for kb at the data bank's start
** (F1: ka1 failed there); and an offset from $8000 past the object's end, which didn't wrap, gave an immediate
** ld65 refused in the small model and the bank above in the large (F2: ka3 failed in both, and ka2 with xa,
** whose size isn't known where it is indexed). Natively the bank is ^sym (codegen816.c's n816_getimmed), such an
** offset is taken less $10000, and an address immediate with an offset below 0 or from $8000 is .loword's. ka4
** guards that last: &kb[0x8000u] folds to _kb-32768, which ld65 refused as a plain immediate.
** The second review's N2 (27): that address as a static initialiser, kinit, took its bank from _kb-1, the bank below
** kb's in the large model (it failed there against the compiler before the fix); natively it is kb's.
** It includes a header, so that test/oocc/large/run.sh, whose data bank starts at $1000, leaves it out: run.sh runs
** it in both models, linked by lib/native816-large.cfg in the large one, where kb is the bank's first byte.
** expect: 42 */

#include <stddef.h>

/* first: the first object of RODATA, at the data bank's start in the large model (checked below) */
static const unsigned char kb[8] = { 11, 12, 13, 14, 15, 16, 17, 18 };
/* an array declared without its size here, defined at the end */
extern unsigned char xa[];

struct rec {
    int a;
    unsigned char c;
    long l;
};

static unsigned char ca[8];
static int ia[8];
static long la[8];
static struct rec ra[8];
static unsigned char big[0x8100];
static const unsigned ua[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };

/* the indexes, in variables */
static volatile unsigned um1 = 0xFFFFu;              /* -1 */
static volatile unsigned um2 = 0xFFFEu;              /* -2 */
static volatile unsigned long ulm1 = 0xFFFFFFFFUL;   /* -1 */
static volatile unsigned long ulm2 = 0xFFFFFFFEUL;   /* -2 */
static volatile unsigned long ulm16 = 0xFFFFFFF0UL;  /* -16 */
static volatile unsigned long ul64k = 0x10003UL;     /* 3, past 16 bits */

/* char */
static int cr1(void) { return (ca + 4)[0xFFFEu] == (ca + 4)[um2]; }
static int cr2(void) { return (ca + 4)[1UL - 2] == (ca + 4)[ulm1]; }
static int cr3(void) { return *(ca + 4 + 0xFFFEu) == *(ca + 4 + um2); }
static int cr4(void)
{
    return *(ca + 4 - 0xFFFEu) == *(ca + 4 - um2) && *(ca + 4 - 0xFFFFFFFEUL) == *(ca + 4 - ulm2);
}
static int cr5(void) { return &(ca + 4)[0xFFFEu] == &(ca + 4)[um2] && &ca[0x10003UL] == &ca[ul64k]; }
static void cw1(void) { (ca + 4)[0xFFFEu] = 0x5A; }
/* int */
static int ir1(void) { return (ia + 4)[0xFFFEu] == (ia + 4)[um2]; }
static int ir2(void) { return (ia + 4)[1UL - 2] == (ia + 4)[ulm1]; }
static int ir3(void) { return *(ia + 4 - 0xFFFEu) == *(ia + 4 - um2) && ia[0x10003UL] == ia[ul64k]; }
static void iw1(void) { (ia + 4)[1UL - 2] += 0x1111; }
/* long */
static int lr1(void) { return (la + 4)[0xFFFEu] == (la + 4)[um2]; }
static int lr2(void) { return (la + 4)[1UL - 2] == (la + 4)[ulm1]; }
static void lw1(void) { (la + 4)[0xFFFEu] = 0x12345678L; }
/* struct */
static int rr1(void) { return (ra + 4)[0xFFFEu].l == (ra + 4)[um2].l && (ra + 4)[0xFFFEu].c == (ra + 4)[um2].c; }
static int rr2(void) { return (ra + 4)[1UL - 2].a == (ra + 4)[ulm1].a; }
static void rw1(void) { (ra + 4)[1UL - 2].c = 0xC3; (ra + 4)[0xFFFEu].a = -5; }
/* UPSTREAM-BUGS.md's two repros */
static int up1(void) { return (ca + 4)[(0u & 3) - 2]; }
static int up2(void) { return (ua + 4)[1UL - 2]; }
/* an object over 32 KB: an offset from $8000 within it */
static int br1(void) { return (big + 0x8000)[0xFFFFFFF0UL] == (big + 0x8000)[ulm16]; }
static void bw1(void) { (big + 0x8000)[0xFFFFFFF0UL] = 0x77; }
/* review F1: an address below the object's start, the object at the data bank's start in the large model, where
** the bank was taken from ^(sym+offs), the bank below; and an array whose size isn't known where it is indexed */
static int ka1(void) { return &(kb + 4)[0xFFFFFFF0UL] == &(kb + 4)[ulm16] && &(kb + 4)[1UL - 6] == &(kb + 4)[ulm1 - 4]; }
static int ka2(void)
{
    return &(xa + 4)[0xFFFFFFF0UL] == &(xa + 4)[ulm16] && (xa + 4)[0xFFFFFFFEUL] == (xa + 4)[ulm2] &&
           &xa[0xFFFFu] == &xa[um1] && xa[0xFFFFu] == xa[um1];
}
/* review F2: an offset from $8000 past the object's end, which didn't wrap; ld65 refused it in the small model */
/* the second review's N2: the address ka3 takes as an initialiser, one less $10000 past kb's end */
static const unsigned char *kinit = &kb[0xFFFFu];
static int ka3(void) { return &ca[0xFFFFu] == &ca[um1] && &(ca + 1)[0xFFFEu] == &(ca + 1)[um2]; }
static int ka4(void) { return (ca + 1)[0xFFFEu] == (ca + 1)[um2] && &kb[0x8000u] == &kb[um1 - 0x7FFF]; }
/* locals */
static int lc1(void)
{
    unsigned char b[8];
    int i;
    for (i = 0; i < 8; ++i) b[i] = (unsigned char) (i * 3 + 1);
    return (b + 4)[0xFFFEu] == (b + 4)[um2] && (b + 4)[1UL - 2] == (b + 4)[ulm1] &&
           *(b + 4 - 0xFFFEu) == *(b + 4 - um2) && (b + 4)[0xFFFEu] == 7;
}
static int lc2(void)
{
    long b[4];
    b[1] = 0x11112222L;
    b[2] = 0x33334444L;
    (b + 3)[0xFFFEu] += 1;
    return (b + 3)[1UL - 2] == (b + 3)[ulm1] && b[1] == 0x11112223L && (b + 2)[0xFFFFu] == b[1];
}

int main(void)
{
    int i;
    for (i = 0; i < 8; ++i) {
        ca[i] = (unsigned char) (i + 1);
        ia[i] = i * 100 + 1;
        la[i] = 0x10001L * (i + 1);
        ra[i].a = i * 7;
        ra[i].c = (unsigned char) (0x80 + i);
        ra[i].l = -0x10000L * (i + 1);
    }
    big[0x7FF0] = 0x66;

    if (!cr1() || (ca + 4)[0xFFFEu] != 3) return 1;
    if (!cr2() || (ca + 4)[1UL - 2] != 4) return 2;
    if (!cr3() || *(ca + 4 + 0xFFFEu) != 3) return 3;
    if (!cr4() || *(ca + 4 - 0xFFFEu) != 7) return 4;
    if (!cr5()) return 5;
    cw1();
    if (ca[2] != 0x5A || ca[1] != 2 || ca[3] != 4) return 6;
    if (!ir1() || (ia + 4)[0xFFFEu] != 201) return 7;
    if (!ir2() || (ia + 4)[1UL - 2] != 301) return 8;
    if (!ir3() || ia[0x10003UL] != 301) return 9;
    iw1();
    if (ia[3] != 0x1111 + 301 || ia[2] != 201 || ia[4] != 401) return 10;
    if (!lr1() || (la + 4)[0xFFFEu] != 0x30003L) return 11;
    if (!lr2() || (la + 4)[1UL - 2] != 0x40004L) return 12;
    lw1();
    if (la[2] != 0x12345678L || la[1] != 0x20002L || la[3] != 0x40004L) return 13;
    if (!rr1() || (ra + 4)[0xFFFEu].l != -0x30000L || (ra + 4)[0xFFFEu].c != 0x82) return 14;
    if (!rr2() || (ra + 4)[1UL - 2].a != 21) return 15;
    rw1();
    if (ra[3].c != 0xC3 || ra[2].a != -5 || ra[2].c != 0x82 || ra[3].a != 21 || ra[4].c != 0x84) return 16;
    if (!br1() || (big + 0x8000)[0xFFFFFFF0UL] != 0x66) return 17;
    bw1();
    if (big[0x7FF0] != 0x77 || big[0x7FEF] != 0 || big[0x7FF1] != 0) return 18;
    if (!lc1()) return 19;
    if (!lc2()) return 20;
    if (up1() != ca[2] || up2() != 4) return 21;
#ifdef __OOCC_LARGE__
    if (((unsigned long) (const void *) kb & 0xFFFF) != 0) return 22;     /* else ka1 checks less */
#endif
    xa[2] = 0x2A;
    if (!ka1()) return 23;
    if (!ka2() || (xa + 4)[0xFFFFFFFEUL] != 0x2A) return 24;
    if (!ka3()) return 25;
    if (!ka4()) return 26;
    if (kinit != &kb[um1]) return 27;
    return 42;
}

unsigned char xa[8];
