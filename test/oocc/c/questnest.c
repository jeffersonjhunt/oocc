/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the upstream fixes (plans/upstream-three.md, oodos's ask 6): a "?:" nested in another's false arm, where
** the outer true arm is converted to the result's type (a long, an unsigned long, a function pointer, or a data
** pointer in the large model). cc65 made the true arm's conversion after the false arm and moved it in front of
** the true arm's jump to the end, but the conversion's first insn kept the labels where the false arm's own code
** ends: the inner "?:"'s end. So the inner value, already wide, was converted again from its low word. Natively
** those labels stay at the end (expr.c's MoveTrueCvt). Nesting in the true arm, the false arm, both, and three
** deep; a constant and a variable in each arm. Each check returns its own number; all pass: 42.
** Each failing check is printed. Seen to fail against the compiler before the fix, plain and -O, both models:
** 1-12 and 18 (15-17 in the large model only, and 19, which crashes, run alone); 13 and 14 nest in the true arm
** alone, a shape that was right, kept as guards.
** expect: 42 */

#include <stdio.h>

static long lp = 0x12345678L, lq = -0x0ABCDEF0L;
static unsigned long up = 0x8765ABCDUL, uq = 0xFEDC0123UL;
static int iv = -7;
static unsigned uv = 0xFFF0u;
static char a, b;
static char *pp = &a, *pq = &b;
static int f1(void) { return 1; }
static int f2(void) { return 2; }
static int (*fp1)(void) = f1;

/* false arm: the ask's shape, a constant or a variable in the outer true arm and in the inner arms */
static long l1(int c, int o) { return c ? 0 : o ? lp : lq; }
static long l2(int c, int o) { return c ? iv : o ? lp : lq; }
static long l3(int c, int o) { return c ? 0 : o ? 0x12345678L : lq; }
static long l4(int c, int o) { return c ? iv : o ? lp : -0x0ABCDEF0L; }
static unsigned long u1(int c, int o) { return c ? 0 : o ? up : uq; }
static unsigned long u2(int c, int o) { return c ? uv : o ? up : uq; }
static unsigned long u3(int c, int o) { return c ? 5 : o ? 0x8765ABCDUL : uq; }
/* both arms nest */
static long b1(int c, int o, int p) { return c ? (o ? iv : 3) : (p ? lp : lq); }
static unsigned long b2(int c, int o, int p) { return c ? (o ? uv : 0) : (p ? up : 0xFEDC0123UL); }
/* three deep, in the false arms */
static long t1(int c, int o, int p) { return c ? 0 : o ? iv : p ? lp : lq; }
static unsigned long t2(int c, int o, int p) { return c ? uv : o ? 1 : p ? 0x8765ABCDUL : uq; }
/* three deep, the middle one in the true arm */
static long t3(int c, int o, int p) { return c ? (o ? 0 : p ? lp : lq) : lq; }
/* true arm alone */
static long r1(int c, int o) { return c ? (o ? lp : lq) : 0; }
static long r2(int c, int o) { return c ? (o ? iv : 3) : lp; }
/* function pointers, 4 bytes natively in both models */
static int (*g1(int c, int o))(void) { return c ? 0 : o ? fp1 : f2; }
/* data pointers: 4 bytes in the large model */
static char *d1(int c, int o) { return c ? 0 : o ? pp : pq; }
static char *d2(int c, int o) { return c ? 0 : o ? pp : &b; }
static char *d3(int c, int o, int p) { return c ? 0 : o ? 0 : p ? &a : pq; }

static int first;

static void check(int n, int ok)
{
    if (!ok) {
        printf("questnest: check %d fails\n", n);
        if (!first) first = n;
    }
}

int main(void)
{
    check(1, l1(0, 1) == 0x12345678L && l1(0, 0) == -0x0ABCDEF0L && l1(1, 1) == 0);
    check(2, l2(0, 1) == 0x12345678L && l2(0, 0) == -0x0ABCDEF0L && l2(1, 0) == -7);
    check(3, l3(0, 1) == 0x12345678L && l3(0, 0) == -0x0ABCDEF0L && l3(1, 1) == 0);
    check(4, l4(0, 1) == 0x12345678L && l4(0, 0) == -0x0ABCDEF0L && l4(1, 0) == -7);
    check(5, u1(0, 1) == 0x8765ABCDUL && u1(0, 0) == 0xFEDC0123UL && u1(1, 1) == 0);
    check(6, u2(0, 1) == 0x8765ABCDUL && u2(0, 0) == 0xFEDC0123UL && u2(1, 0) == 0xFFF0UL);
    check(7, u3(0, 1) == 0x8765ABCDUL && u3(0, 0) == 0xFEDC0123UL && u3(1, 0) == 5);
    check(8, b1(0, 0, 1) == 0x12345678L && b1(0, 0, 0) == -0x0ABCDEF0L &&
             b1(1, 1, 0) == -7 && b1(1, 0, 0) == 3);
    check(9, b2(0, 0, 1) == 0x8765ABCDUL && b2(0, 0, 0) == 0xFEDC0123UL &&
             b2(1, 1, 0) == 0xFFF0UL && b2(1, 0, 0) == 0);
    check(10, t1(0, 0, 1) == 0x12345678L && t1(0, 0, 0) == -0x0ABCDEF0L &&
              t1(1, 0, 0) == 0 && t1(0, 1, 0) == -7);
    check(11, t2(0, 0, 1) == 0x8765ABCDUL && t2(0, 0, 0) == 0xFEDC0123UL &&
              t2(1, 0, 0) == 0xFFF0UL && t2(0, 1, 0) == 1);
    check(12, t3(1, 0, 1) == 0x12345678L && t3(1, 0, 0) == -0x0ABCDEF0L &&
              t3(1, 1, 0) == 0 && t3(0, 0, 1) == -0x0ABCDEF0L);
    check(13, r1(1, 1) == 0x12345678L && r1(1, 0) == -0x0ABCDEF0L && r1(0, 1) == 0);
    check(14, r2(1, 1) == -7 && r2(1, 0) == 3 && r2(0, 1) == 0x12345678L);
    check(15, d1(0, 1) == &a && d1(0, 0) == &b && d1(1, 0) == 0);
    check(16, d2(0, 1) == &a && d2(0, 0) == &b && d2(1, 0) == 0);
    check(17, d3(0, 0, 1) == &a && d3(0, 0, 0) == &b && d3(0, 1, 0) == 0 && d3(1, 0, 0) == 0);
    check(18, g1(0, 1) == f1 && g1(0, 0) == f2 && g1(1, 0) == 0);
    /* last: with the bug, the call goes to the wrong bank and crashes */
    if (!first) check(19, g1(0, 1)() + g1(0, 0)() == 3);
    return first ? first : 42;
}
