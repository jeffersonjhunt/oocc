/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the upstream fixes (plans/upstream-three.md, review F3): a "?:" whose operands are structs of 3 bytes or more
** than 4, which no basic type replaces. cc65 loaded the chosen operand's first bytes as if they were its address, so
** (c ? s1 : s2).y read through them, and an assignment from it stopped the compiler: "Internal compiler error:
** Unknown address type: 0420" (UPSTREAM-BUGS.md). Natively the "?:" holds the chosen struct's address (expr.c's
** IsStructByAddr). Sizes 3, 5, 6 and 8 and one with an array member, static, local and through pointers; the
** result as an assignment's source, and its members read, returned and passed as arguments, nested and with a
** constant condition. A struct of these sizes isn't passed or returned by value at all (cc65 refuses it), so a
** member stands in for it there. Each check returns its own number; all pass: 42.
** Seen to fail against the compiler before the fix, both models, plain and -O: each function with an assignment
** from a "?:" (as3-asa, nest, ptrs, local, and main's constant condition) stopped the compiler alone ("Unknown
** address type"); with those left out, each member read failed (checks 1, 2, 15 and 16).
** The second review's N3 (checks 19-22): against the compiler before its fix, both models, pd6 and pd8 stopped the
** compiler, "Unsupported deferred operand size: 6" (8 for pd8); pd3 (3 bytes, saved as 4) and pdy passed.
** expect: 42 */

struct s3 { unsigned char a; int b; };
struct s5 { long l; unsigned char c; };
struct s6 { long x; int y; };
struct s8 { long a; long b; };
struct sa { int n; char name[7]; };

static struct s3 a3 = { 1, 1001 }, b3 = { 2, 2002 }, t3;
static struct s5 a5 = { 0x10000001L, 11 }, b5 = { 0x20000002L, 22 }, t5;
static struct s6 a6 = { 0x30000003L, 33 }, b6 = { 0x40000004L, 44 }, t6;
static struct s8 a8 = { 5L, 0x55555555L }, b8 = { 6L, 0x66666666L }, t8;
static struct sa aa = { 7, "seven" }, ba = { 8, "eight" }, ta;
static struct s6 c6 = { 0x50000005L, 55 };

static int take(int a, long b) { return a * 100 + (int) b; }

static int y6(int c) { return (c ? a6 : b6).y; }
static long x6(int c) { return (c ? a6 : b6).x; }
static char nm(int c, int i) { return (c ? aa : ba).name[i]; }
static void as6(int c) { t6 = c ? a6 : b6; }
static void as3(int c) { t3 = c ? a3 : b3; }
static void as5(int c) { t5 = c ? a5 : b5; }
static void as8(int c) { t8 = c ? a8 : b8; }
static void asa(int c) { ta = c ? aa : ba; }
static void nest(int c, int d) { t6 = c ? a6 : d ? b6 : c6; }
static void ptrs(int c, const struct s6 *p, const struct s6 *q) { t6 = c ? *p : *q; }
/* the second review's N3: an operand with a post-increment or -decrement, which is done at the operand's sequence
** point with the chosen struct's address held: each returns the index after it, which moved once */
static struct s6 arr6[3] = { { 1L, 101 }, { 2L, 202 }, { 3L, 303 } };
static struct s3 arr3[3] = { { 1, 11 }, { 2, 22 }, { 3, 33 } };
static struct s8 arr8[3] = { { 1L, 10L }, { 2L, 20L }, { 3L, 30L } };
static int pd6(int c) { int i = 1; t6 = c ? arr6[i--] : arr6[i++]; return i; }
static int pd3(int c) { int i = 1; t3 = c ? arr3[i++] : arr3[i--]; return i; }
static int pd8(int c, const struct s8 *p) { t8 = c ? *p++ : *p--; return (int) (p - arr8); }
static int pdy(int c, int *i) { return (c ? arr6[(*i)++] : arr6[(*i)--]).y; }
static int local(int c)
{
    struct s8 l1, l2, r;
    l1.a = 100; l1.b = 200; l2.a = 300; l2.b = 400;
    r = c ? l1 : l2;
    return (int) (r.a + r.b) + (int) (c ? l2 : l1).b;
}

int main(void)
{
    if (y6(1) != 33 || y6(0) != 44 || x6(1) != 0x30000003L || x6(0) != 0x40000004L) return 1;
    if (nm(1, 0) != 's' || nm(0, 4) != 't' || (1 ? aa : ba).n != 7) return 2;
    as6(1); if (t6.x != 0x30000003L || t6.y != 33) return 3;
    as6(0); if (t6.x != 0x40000004L || t6.y != 44) return 4;
    as3(1); if (t3.a != 1 || t3.b != 1001) return 5;
    as3(0); if (t3.a != 2 || t3.b != 2002) return 6;
    as5(1); if (t5.l != 0x10000001L || t5.c != 11) return 7;
    as5(0); if (t5.l != 0x20000002L || t5.c != 22) return 7;
    as8(1); if (t8.a != 5L || t8.b != 0x55555555L) return 8;
    as8(0); if (t8.a != 6L || t8.b != 0x66666666L) return 8;
    asa(1); if (ta.n != 7 || ta.name[4] != 'n' || ta.name[5] != 0) return 9;
    asa(0); if (ta.n != 8 || ta.name[4] != 't') return 9;
    nest(1, 0); if (t6.y != 33) return 10;
    nest(0, 1); if (t6.y != 44) return 11;
    nest(0, 0); if (t6.y != 55 || t6.x != 0x50000005L) return 12;
    ptrs(1, &c6, &a6); if (t6.y != 55) return 13;
    ptrs(0, &c6, &a6); if (t6.y != 33) return 14;
    if (take((1 ? a3 : b3).a, (1 ? a3 : b3).b) != 1101 || take((0 ? a3 : b3).a, 2) != 202) return 15;
    if (take((y6(1) == 33 ? b5 : a5).c, (y6(0) == 33 ? b6 : a6).x) != 2203) return 16;
    if (local(1) != 700 || local(0) != 900) return 17;
    t6 = 0 ? a6 : b6; if (t6.y != 44) return 18;
    if (pd6(1) != 0 || t6.y != 202 || t6.x != 2L || pd6(0) != 2 || t6.y != 202) return 19;
    if (pd3(1) != 2 || t3.b != 22 || pd3(0) != 0 || t3.a != 2) return 20;
    if (pd8(1, arr8 + 1) != 2 || t8.b != 20L || pd8(0, arr8 + 2) != 1 || t8.a != 3L) return 21;
    { int i = 0, a = pdy(1, &i), b = pdy(1, &i), d = pdy(0, &i);
      if (a != 101 || b != 202 || d != 303 || i != 1) return 22; }
    return 42;
}
