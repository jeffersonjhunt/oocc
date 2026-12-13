/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: structs and unions returned by value of any size (spec/abi-65816.md sections 3 and 4). One of 1, 2 or 4
** bytes comes back in A (and X), as before; any other by a hidden address: the caller makes the space and passes its
** address in A (A and X in the large data model), every argument on the stack, and the callee copies its result
** there and returns the address. For each size from 1 to 9 and 64: assigned, through an assignment chain, through
** "?:" (both arms, and a member of its result), through a function pointer, from a variadic function and from one
** called without a prototype, a member of the result used directly (f().c[k]), passed straight to another call (by
** value) and returned straight from another (return f()), discarded (its side effect seen, the stack balanced), and
** one call in another's arguments; called through a prototype before its definition (a call to a function
** declared to return 3 or more than 4 bytes compiled before 1.5, passing no hidden address); returned from a parameter, a local, a global and "*p". The bytes around each
** destination are checked untouched, and a union of 3 bytes and a struct of 7 with a long and a function pointer.
** A failing check prints its size and number and returns 1; all pass: 42. expect: 42 */
#include <stdarg.h>
#include <stdio.h>

static int calls;               /* the side effect a discarded call leaves */
static int bad;

static void fail (int size, int k)
{
    if (!bad) {
        printf ("size %d, check %d\n", size, k);
    }
    bad = 1;
}

#define DEF(N)                                                                                                    \
struct s##N { unsigned char c[N]; };                                                                              \
static struct s##N g##N;                                                                                          \
static struct s##N mk##N (int seed)                                                                               \
{                                                                                                                 \
    struct s##N s;                                                                                                \
    int i;                                                                                                        \
    ++calls;                                                                                                      \
    for (i = 0; i < N; ++i) {                                                                                     \
        s.c[i] = (unsigned char) (seed + i * 7);                                                                  \
    }                                                                                                             \
    return s;                                                                                                     \
}                                                                                                                 \
static int ok##N (struct s##N s, int seed)                                                                        \
{                                                                                                                 \
    int i;                                                                                                        \
    for (i = 0; i < N; ++i) {                                                                                     \
        if (s.c[i] != (unsigned char) (seed + i * 7)) {                                                           \
            return 0;                                                                                             \
        }                                                                                                         \
    }                                                                                                             \
    return 1;                                                                                                     \
}                                                                                                                 \
static struct s##N id##N (struct s##N s) { return s; }                                                            \
static struct s##N fromg##N (void) { return g##N; }                                                               \
static struct s##N fromp##N (const struct s##N* p) { return *p; }                                                 \
static struct s##N again##N (int seed) { return mk##N (seed); }                                                   \
static struct s##N pick##N (int a, long b, int which) { return which ? mk##N (a) : mk##N ((int) b); }             \
static struct s##N va##N (int n, ...)                                                                             \
{                                                                                                                 \
    va_list ap;                                                                                                   \
    int seed = 0;                                                                                                 \
    va_start (ap, n);                                                                                             \
    while (n-- > 0) {                                                                                             \
        seed += va_arg (ap, int);                                                                                 \
    }                                                                                                             \
    va_end (ap);                                                                                                  \
    return mk##N (seed);                                                                                          \
}                                                                                                                 \
struct s##N kr##N ();                                                                                             \
static struct s##N late##N (int a, int seed);                                                                     \
static struct s##N (*fp##N) (int seed) = mk##N;                                                                   \
static void test##N (void)                                                                                        \
{                                                                                                                 \
    struct { char before; struct s##N v; char after; } d, e;                                                      \
    struct s##N* p;                                                                                               \
    int c = 1, n;                                                                                                 \
    d.before = e.before = 0x55;                                                                                   \
    d.after = e.after = 0x66;                                                                                     \
    d.v = mk##N (10);                                                                                             \
    if (!ok##N (d.v, 10) || d.before != 0x55 || d.after != 0x66) fail (N, 1);                                     \
    d.v = e.v = mk##N (11);                                                                                       \
    if (!ok##N (d.v, 11) || !ok##N (e.v, 11) || e.before != 0x55 || e.after != 0x66) fail (N, 2);                 \
    d.v = c ? mk##N (12) : mk##N (13);                                                                            \
    if (!ok##N (d.v, 12)) fail (N, 3);                                                                            \
    d.v = c - 1 ? mk##N (12) : mk##N (13);                                                                        \
    if (!ok##N (d.v, 13)) fail (N, 4);                                                                            \
    if ((c ? mk##N (14) : mk##N (15)).c[N - 1] != (unsigned char) (14 + (N - 1) * 7)) fail (N, 5);                \
    d.v = fp##N (16);                                                                                             \
    if (!ok##N (d.v, 16)) fail (N, 6);                                                                            \
    if (fp##N (17).c[0] != 17) fail (N, 7);                                                                       \
    d.v = va##N (3, 5, 6, 7);                                                                                     \
    if (!ok##N (d.v, 18)) fail (N, 8);                                                                            \
    d.v = kr##N (19);                                                                                             \
    if (!ok##N (d.v, 19)) fail (N, 9);                                                                            \
    if (mk##N (20).c[N / 2] != (unsigned char) (20 + (N / 2) * 7)) fail (N, 10);                                  \
    if (!ok##N (mk##N (21), 21)) fail (N, 11);                                                                    \
    if (!ok##N (id##N (mk##N (22)), 22)) fail (N, 12);                                                            \
    d.v = again##N (23);                                                                                          \
    if (!ok##N (d.v, 23)) fail (N, 13);                                                                           \
    n = calls;                                                                                                    \
    mk##N (24);                                                                                                   \
    va##N (1, 2);                                                                                                 \
    fp##N (25);                                                                                                   \
    if (calls != n + 3) fail (N, 14);                                                                             \
    g##N = mk##N (26);                                                                                            \
    d.v = fromg##N ();                                                                                            \
    if (!ok##N (d.v, 26)) fail (N, 15);                                                                           \
    e.v = mk##N (27);                                                                                             \
    p = &e.v;                                                                                                     \
    d.v = fromp##N (p);                                                                                           \
    if (!ok##N (d.v, 27)) fail (N, 16);                                                                           \
    d.v = id##N (e.v);                                                                                            \
    if (!ok##N (d.v, 27)) fail (N, 17);                                                                           \
    d.v = pick##N (28, 29L, 0);                                                                                   \
    if (!ok##N (d.v, 29)) fail (N, 18);                                                                           \
    *p = pick##N (30, 31L, 1);                                                                                    \
    if (!ok##N (e.v, 30) || e.before != 0x55 || e.after != 0x66) fail (N, 19);                                    \
    if (ok##N (mk##N (33), mk##N (33).c[0]) != 1 || mk##N (34).c[0] + mk##N (35).c[0] != 69) fail (N, 20);       \
    if (d.before != 0x55 || d.after != 0x66) fail (N, 21);                                                        \
    d.v = late##N (1, 36);                                                                                        \
    if (!ok##N (d.v, 36) || late##N (2, 37).c[0] != 37) fail (N, 22);                                            \
}                                                                                                                 \
static struct s##N late##N (int a, int seed) { return mk##N (seed + a - a); }                                     \
struct s##N kr##N (seed) int seed; { return mk##N (seed); }

DEF(1)
DEF(2)
DEF(3)
DEF(4)
DEF(5)
DEF(6)
DEF(7)
DEF(8)
DEF(9)
DEF(64)

/* a union of 3 bytes, and a struct of 7 with a long and a function pointer */
union u3 { char c[3]; int i; };
struct m7 { long l; char ch; int (*f) (void); };
static int seven (void) { return 7; }
static union u3 mku (int i) { union u3 u; u.c[0] = 1; u.c[1] = 2; u.c[2] = (char) i; return u; }
static struct m7 mkm (long l, union u3 u) { struct m7 m; m.l = l; m.ch = u.c[2]; m.f = seven; return m; }

int main (void)
{
    union u3 u;
    struct m7 m;
    test1 ();
    test2 ();
    test3 ();
    test4 ();
    test5 ();
    test6 ();
    test7 ();
    test8 ();
    test9 ();
    test64 ();
    u = mku (3);
    if (u.c[0] != 1 || u.c[1] != 2 || u.c[2] != 3) fail (3, 100);
    m = mkm (100000L, mku (9));
    if (m.l != 100000L || m.ch != 9 || m.f () != 7) fail (7, 101);
    if (mkm (-5L, u).f () + mkm (-5L, u).ch != 10) fail (7, 102);
    return bad ? 1 : 42;
}
