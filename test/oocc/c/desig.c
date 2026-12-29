/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122: C99's designated initializers (6.7.8). (a) the issue's examples; (b) elements given out of order and a
** nested designator; (c) positional elements after a designator, at the deepest level it reached and then upward, and
** a designator in a level without braces going back to the braced one; (d) a later initializer over an earlier one,
** only the subobject it names; (e) arrays of unknown size, their count the highest index given; (f) unions; (g)
** bit-fields designated out of order, one given twice, an unnamed one between them left 0; (h) strings and addresses
** at their places; (i) automatic aggregates with computed elements out of order and one overridden, made again on
** each pass of a loop, the bytes around them untouched; (j) long long and unsigned long long members and elements
** designated, static and automatic (8 bytes each); (k) a subobject given again by its own braces or a string, all of
** it replaced, what the new one doesn't give 0 (C99 6.7.8p19), and in a function the computed elements given over
** not evaluated; (l) oocc#221: designators naming members of an anonymous struct and an anonymous union, one nested in
** the other, and the positional elements after them going on in the anonymous member, static and automatic (anonymous
** members are C11's: not under --standard c99, which drops them, with a warning); (m) oocc#232: a later union
** member's initializer over an earlier one's replaces the whole union, the earlier member's other bytes 0 (C11
** 6.7.9p17-19), by a union named and by an anonymous one, nested too, static and automatic. Each check returns its own number;
** all pass: 0. The host's gcc -std=c99 builds it too and must exit 0. expect: 0 */

#include <string.h>

struct p { int x, y; };
struct pa { struct p a; int z; };
struct three { char c; long l; int i; };
union u { int i; char c; long l; };
struct withu { int tag; union u v; int after; };
struct bits { unsigned a : 3; unsigned : 2; unsigned b : 4; unsigned c : 5; int d; };
struct named { char name[4]; int n; };
struct fp { int (*f) (int); const char* s; int* q; };

static int g = 7;
static int inc (int v) { return v + 1; }
static int f (int v) { return v * 10; }

/* (a) */
static struct p a1 = { .y = 2, .x = 1 };
static int a2[4] = { [2] = 5 };

/* (b) */
static int b1[4] = { [1] = 1, [3] = 3 };
static struct p b2[3] = { [1].y = 3, [0] = { .x = 1 } };
static long b3[3] = { [2] = 0x12345678L, [0] = -2L };

/* (c) */
static int c1[5] = { [2] = 5, 6 };
static struct pa c2 = { .a.x = 1, 2, 3 };
static struct p c3[3] = { { 1, 2 }, [2].x = 5, 6, [1] = { 7 } };
static int c4[2][3] = { [0][1] = 1, 2, 3, [1][0] = 4 };

/* (d) */
static int d1[3] = { [1] = 1, [1] = 2 };
static struct pa d2 = { .a = { 1, 2 }, .a.y = 9 };
static int d3[3] = { [1] = 5, [0] = 1, 2 };
static struct three d4 = { .l = 0x11223344L, .c = 'q', .l = 5 };

/* (e) */
static int e1[] = { [9] = 1 };
static int e2[] = { 1, [5] = 2, 3 };
static char e3[] = { [3] = 'z', [1] = 'y' };
static unsigned esizes[3] = { sizeof e1 / sizeof e1[0], sizeof e2 / sizeof e2[0], sizeof e3 };

/* (f) */
static union u f1 = { .c = 'x' };
static struct withu f2 = { .v.l = 0x01020304L, .after = 4, .tag = 1 };
static union u f3 = { .i = 1, .c = 'k' };

/* (g) */
static struct bits g1 = { .c = 21, .a = 5, .d = -1, .b = 9 };
static struct bits g2 = { .b = 3, .b = 12 };
static struct bits g3 = { 6, 7, 30, 8 };
static struct bits g4 = { .b = 15, 31 };

/* (h) */
static struct named h1 = { .n = 3, .name = "ab" };
static char h2[4][3] = { [2] = "xy", [0] = "a" };
static const char* h3[3] = { [2] = "two", [0] = "str" };
static int* h4[3] = { [2] = &g, [1] = 0 };
static struct fp h5 = { .q = &g, .f = inc, .s = "s" };

/* (j) */
struct ll { char c; long long a; unsigned long long b; int after; };
static struct ll j1 = { .b = 0x8000000000000001ULL, .after = 9, .a = -5LL, .c = 1 };
static long long j2[4] = { [3] = 0x123456789ALL, [1] = -1LL };
static unsigned long long j3[] = { [2] = 0xFFFFFFFFFFFFFFFFULL, [0] = 0x0102030405060708ULL };
static unsigned j3count = sizeof j3 / sizeof j3[0];

static int longlongs (long long k)
{
    struct ll a = { .after = (int) k, .b = (unsigned long long) k << 40, .a = k * -3, .c = 2 };
    long long b[3] = { [2] = k + 0x100000000LL, [0] = 7 };
    if (j1.c != 1 || j1.a != -5LL || j1.b != 0x8000000000000001ULL || j1.after != 9) return 36;
    if (j2[0] != 0 || j2[1] != -1LL || j2[2] != 0 || j2[3] != 0x123456789ALL) return 37;
    if (j3count != 3 || j3[0] != 0x0102030405060708ULL || j3[1] != 0 || j3[2] != 0xFFFFFFFFFFFFFFFFULL) return 38;
    if (a.c != 2 || a.a != k * -3 || a.b != (unsigned long long) k << 40 || a.after != (int) k) return 39;
    if (b[0] != 7 || b[1] != 0 || b[2] != k + 0x100000000LL) return 40;
    return 0;
}

/* (k) */
struct ent { char name[6]; struct p at; int flags; };
static struct p k1[2] = { [0] = { 1, 2 }, [0] = { 7 } };
static struct named k2 = { .name = "abc", .n = 4, .name = "x" };
static struct ent k3[2] = { [1] = { "dflt", { 1, 2 }, 3 }, [1].at = { .y = 5 }, [1].name = "b" };
static int kcalls;
static int kf (int v) { ++kcalls; return v; }

static int replaced (int k)
{
    struct p a[2] = { [0] = { kf (k), kf (k + 1) }, [1].y = 4, [0] = { 7 } };
    struct ent e = { "dflt", { kf (k), 2 }, 3, .at = { .y = k } };
    if (k1[0].x != 7 || k1[0].y != 0 || k1[1].x != 0 || k1[1].y != 0) return 41;
    if (strcmp (k2.name, "x") != 0 || k2.name[1] != 0 || k2.name[2] != 0 || k2.name[3] != 0 || k2.n != 4) return 42;
    if (strcmp (k3[1].name, "b") != 0 || k3[1].name[2] != 0 || k3[1].name[3] != 0 || k3[1].at.x != 0 ||
        k3[1].at.y != 5 || k3[1].flags != 3 || k3[0].flags != 0) return 43;
    if (a[0].x != 7 || a[0].y != 0 || a[1].x != 0 || a[1].y != 4) return 44;
    if (strcmp (e.name, "dflt") != 0 || e.at.x != 0 || e.at.y != k || e.flags != 3) return 45;
    if (kcalls != 0) return 46;
    return 0;
}

/* (l) */
#if !defined (__OOCC_STD__) || __OOCC_STD__ == __OOCC_STD_CC65__
struct anon {
    int tag;
    union { int i; char c; long l; };
    struct { int x; int y; union { int u1; long u2; }; };
    int after;
};
static struct anon l1 = { .c = 'm', .tag = 1 };
static struct anon l2 = { .y = 3, 4, .after = 5, .i = 6 };
static struct anon l3 = { .u2 = 0x01020304L, 9, .x = 2 };
static struct anon l4 = { 1, { 2 }, .y = 3 };

static int anons (int k)
{
    struct anon a = { .after = k, .y = f (k), .l = 7 };
    struct anon b = { .x = k, k + 1, .u1 = inc (k), k + 2 };
    if (l1.tag != 1 || l1.c != 'm' || l1.x != 0 || l1.y != 0 || l1.u2 != 0 || l1.after != 0) return 47;
    if (l2.tag != 0 || l2.i != 6 || l2.x != 0 || l2.y != 3 || l2.u1 != 4 || l2.after != 5) return 48;
    if (l3.u2 != 0x01020304L || l3.x != 2 || l3.y != 0 || l3.after != 9) return 49;
    if (l4.tag != 1 || l4.i != 2 || l4.x != 0 || l4.y != 3 || l4.u2 != 0 || l4.after != 0) return 50;
    if (a.tag != 0 || a.l != 7 || a.x != 0 || a.y != k * 10 || a.u2 != 0 || a.after != k) return 51;
    if (b.tag != 0 || b.l != 0 || b.x != k || b.y != k + 1 || b.u1 != k + 1 || b.after != k + 2) return 52;
    return 0;
}
#else
static int anons (int k) { return k - k; }
#endif

static int statics (void)
{
    unsigned i;

    if (a1.x != 1 || a1.y != 2) return 1;
    if (a2[0] != 0 || a2[1] != 0 || a2[2] != 5 || a2[3] != 0) return 2;

    if (b1[0] != 0 || b1[1] != 1 || b1[2] != 0 || b1[3] != 3) return 3;
    if (b2[0].x != 1 || b2[0].y != 0 || b2[1].x != 0 || b2[1].y != 3 || b2[2].x != 0 || b2[2].y != 0) return 4;
    if (b3[0] != -2L || b3[1] != 0 || b3[2] != 0x12345678L) return 5;

    if (c1[1] != 0 || c1[2] != 5 || c1[3] != 6 || c1[4] != 0) return 6;
    if (c2.a.x != 1 || c2.a.y != 2 || c2.z != 3) return 7;
    if (c3[0].x != 1 || c3[0].y != 2 || c3[1].x != 7 || c3[1].y != 0 || c3[2].x != 5 || c3[2].y != 6) return 8;
    if (c4[0][0] != 0 || c4[0][1] != 1 || c4[0][2] != 2 || c4[1][0] != 4 || c4[1][1] != 0 || c4[1][2] != 0) return 9;

    if (d1[0] != 0 || d1[1] != 2 || d1[2] != 0) return 10;
    if (d2.a.x != 1 || d2.a.y != 9 || d2.z != 0) return 11;
    if (d3[0] != 1 || d3[1] != 2 || d3[2] != 0) return 12;
    if (d4.c != 'q' || d4.l != 5 || d4.i != 0) return 13;

    if (esizes[0] != 10 || e1[9] != 1) return 14;
    for (i = 0; i < 9; ++i) {
        if (e1[i] != 0) return 15;
    }
    if (esizes[1] != 7 || e2[0] != 1 || e2[1] != 0 || e2[5] != 2 || e2[6] != 3) return 16;
    if (esizes[2] != 4 || e3[0] != 0 || e3[1] != 'y' || e3[2] != 0 || e3[3] != 'z') return 17;

    if (f1.c != 'x') return 18;
    if (f2.tag != 1 || f2.v.l != 0x01020304L || f2.after != 4) return 19;
    if (f3.c != 'k') return 20;

    if (g1.a != 5 || g1.b != 9 || g1.c != 21 || g1.d != -1) return 21;
    if (g2.a != 0 || g2.b != 12 || g2.c != 0 || g2.d != 0) return 22;
    if (g3.a != 6 || g3.b != 7 || g3.c != 30 || g3.d != 8) return 23;
    if (g4.a != 0 || g4.b != 15 || g4.c != 31 || g4.d != 0) return 24;

    if (strcmp (h1.name, "ab") != 0 || h1.n != 3) return 25;
    if (strcmp (h2[0], "a") != 0 || h2[1][0] != 0 || strcmp (h2[2], "xy") != 0 || h2[3][0] != 0) return 26;
    if (strcmp (h3[0], "str") != 0 || h3[1] != 0 || strcmp (h3[2], "two") != 0) return 27;
    if (h4[0] != 0 || h4[1] != 0 || h4[2] != &g || *h4[2] != 7) return 28;
    if (h5.f (1) != 2 || strcmp (h5.s, "s") != 0 || h5.q != &g) return 29;
    return 0;
}

/* (m) */
struct um { union { int i; char c; } u; int after; };
static struct um m1 = { .u.i = 0x1234, .u.c = 5, .after = 7 };
static union { long l; int i; char c; } m2 = { .l = 0x11223344L, .i = 0x5566, .c = 9 };
#if !defined (__OOCC_STD__) || __OOCC_STD__ == __OOCC_STD_CC65__
struct ua { union { int i; char c; }; };
struct un { int tag; struct { int x; union { long l; char c; }; }; };
static struct ua m3 = { .i = 0x1234, .c = 5 };
static struct un m4 = { .tag = 1, .l = 0x11223344L, .c = 6, .x = 2 };
#endif

static int unions (int k)
{
    struct um a = { .u.i = 0x1234 + k, .u.c = (char) k, .after = k };
#if !defined (__OOCC_STD__) || __OOCC_STD__ == __OOCC_STD_CC65__
    struct ua b = { .i = 0x1234 + k, .c = (char) k };
    struct un c = { .tag = k, .l = 0x11223344L + k, .c = (char) (k + 1), .x = k };
#endif
    if (m1.u.i != 5 || m1.after != 7) return 53;
    if (m2.l != 9) return 54;
    if (a.u.i != k || a.after != k) return 55;
#if !defined (__OOCC_STD__) || __OOCC_STD__ == __OOCC_STD_CC65__
    if (m3.i != 5) return 56;
    if (m4.tag != 1 || m4.x != 2 || m4.l != 6) return 57;
    if (b.i != k) return 58;
    if (c.tag != k || c.x != k || c.l != k + 1) return 59;
#endif
    return 0;
}

/* (i) */
static int autos (int k)
{
    char guard1 = 0x11;
    struct p ap = { .y = f (k), .x = 1 };
    char guard2 = 0x22;
    int arr[5] = { [3] = f (k + 1), [1] = k, [3] = 4, [0] = inc (k) };
    char guard3 = 0x33;
    struct pa pa = { .z = k, .a.y = f (k), .a.x = k + 2, .a.y = 6 };
    struct three t = { .i = inc (k), .c = (char) k, .l = (long) k * 3 };
    struct bits bt = { .d = k, .b = (unsigned) 3, .a = 1 };

    if (guard1 != 0x11 || guard2 != 0x22 || guard3 != 0x33) return 30;
    if (ap.x != 1 || ap.y != k * 10) return 31;
    if (arr[0] != k + 1 || arr[1] != k || arr[2] != 0 || arr[3] != 4 || arr[4] != 0) return 32;
    if (pa.a.x != k + 2 || pa.a.y != 6 || pa.z != k) return 33;
    if (t.c != (char) k || t.l != (long) k * 3 || t.i != k + 1) return 34;
    if (bt.a != 1 || bt.b != 3 || bt.c != 0 || bt.d != k) return 35;
    return 0;
}

int main (void)
{
    int r = statics ();
    int k;
    if (r != 0) {
        return r;
    }
    for (k = 1; k < 4; ++k) {
        r = autos (k);
        if (r == 0) {
            r = longlongs (k);
        }
        if (r == 0) {
            r = replaced (k);
        }
        if (r == 0) {
            r = anons (k);
        }
        if (r == 0) {
            r = unions (k);
        }
        if (r != 0) {
            return r;
        }
    }
    return 0;
}
