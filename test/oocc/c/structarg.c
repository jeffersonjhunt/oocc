/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: structs and unions passed by value of any size (spec/abi-65816.md section 3): one of another size than 1,
** 2 or 4 bytes is copied into the argument area, its slot its size padded to an even number, and is never in A (and
** X), even as the first argument. Sizes 3, 5, 6, 7, 9 and 64, and a union of 3, each as the first argument, a middle
** one and the last; to a variadic function (read by va_arg) and to one with no prototype (an old-style definition);
** through a function pointer; from a variable, "*p", an array element by a variable index, a member and a "?:"; a
** call made in another call's arguments; the callee's changes to its copy leave the caller's alone; every byte
** checked, and the bytes around the caller's object untouched (a copy one byte long shows there). Each check returns
** its own number; all pass: 42. expect: 42 */
#include <stdarg.h>

struct s3 { char a; int b; };
struct s5 { long a; char b; };
struct s6 { int a, b, c; };
struct s7 { int a, b, c; char d; };
struct s9 { long a, b; char c; };
struct s64 { char c[64]; };
union u3 { char c[3]; int i; };
struct in7 { char x; struct s7 y; char z; };

static int sum (const char *p, int n)
{
    int s = 0, i;
    for (i = 0; i < n; ++i) {
        s += p[i] * (i + 1);
    }
    return s;
}

static int first3 (struct s3 s, int i) { return s.a + s.b + i; }
static int mid3 (int i, struct s3 s, int j) { return s.a + s.b + i - j; }
static int last3 (int i, struct s3 s) { return s.a + s.b + i; }
static int first5 (struct s5 s, int i) { return (int) s.a + s.b + i; }
static int mid5 (int i, struct s5 s, int j) { return (int) s.a + s.b + i - j; }
static int last5 (int i, struct s5 s) { return (int) s.a + s.b + i; }
static int first6 (struct s6 s, int i) { return s.a + s.b + s.c + i; }
static int first7 (struct s7 s, int i) { return s.a + s.b + s.c + s.d + i; }
static int mid7 (long i, struct s7 s, char j) { return (int) i + s.a + s.b + s.c + s.d - j; }
static int last7 (int i, struct s7 s) { return s.a + s.b + s.c + s.d + i; }
static int first9 (struct s9 s, int i) { return (int) (s.a + s.b) + s.c + i; }
static int last9 (int i, struct s9 s) { return (int) (s.a + s.b) + s.c + i; }
static int first64 (struct s64 s, int i) { return sum (s.c, 64) + i; }
static int mid64 (int i, struct s64 s, int j) { return sum (s.c, 64) + i - j; }
static int firstu (union u3 u, int i) { return u.c[0] + u.c[1] + u.c[2] + i; }
static int two (struct s5 s, struct s7 t) { return (int) s.a + s.b + t.a + t.b + t.c + t.d; }
static int only7 (struct s7 s) { return s.a + s.b + s.c + s.d; }
static int nested (struct in7 w, int i) { return w.x + w.y.a + w.y.b + w.y.c + w.y.d + w.z + i; }

/* the callee writes its copy */
static int clob7 (struct s7 s) { s.a = 1000; s.d = 99; return s.a + s.d; }
static int clob64 (int i, struct s64 s) { s.c[0] = 1; s.c[63] = 2; return s.c[0] + s.c[63] + i; }

/* variadic: every argument on the stack, a struct read by va_arg */
static int va (int n, ...)
{
    va_list ap;
    struct s5 a;
    struct s7 b;
    struct s3 c;
    int k;
    va_start (ap, n);
    a = va_arg (ap, struct s5);
    k = va_arg (ap, int);
    b = va_arg (ap, struct s7);
    c = va_arg (ap, struct s3);
    va_end (ap);
    return n + (int) a.a + a.b + k + b.a + b.b + b.c + b.d + c.a + c.b;
}
static int vafirst (struct s7 s, ...)
{
    va_list ap;
    int k;
    va_start (ap, s);
    k = va_arg (ap, int);
    va_end (ap);
    return s.a + s.b + s.c + s.d + k;
}

/* no prototype in scope at the call: an old-style definition after main */
int kr ();
int kr2 ();

/* declared with a prototype, defined after main: before 1.5 a call to it loaded a 3-byte struct into A and X as
** 4 bytes (one past it), though a definition was refused */
static int lat3 (struct s3 s, int i);
static int lat5 (int i, struct s5 s);

static int (*fp7) (struct s7 s, int i) = first7;
static int (*fp64) (int i, struct s64 s, int j) = mid64;

static struct s7 g7[3];
static struct s64 g64;

int main (void)
{
    struct s3 a3;
    struct s5 a5;
    struct s6 a6;
    struct s7 a7, b7, *p7;
    struct s9 a9;
    struct s64 a64;
    union u3 u;
    struct in7 w;
    char before = 0x11;
    struct s7 guarded;
    char after = 0x22;
    int i;

    a3.a = 3; a3.b = 300;
    a5.a = 50000L; a5.b = 5;
    a6.a = 1; a6.b = 2; a6.c = 3;
    a7.a = 10; a7.b = 20; a7.c = 30; a7.d = 4;
    b7.a = 1; b7.b = 2; b7.c = 3; b7.d = 5;
    a9.a = 70000L; a9.b = -69000L; a9.c = 9;
    for (i = 0; i < 64; ++i) {
        a64.c[i] = (char) (i + 1);
        g64.c[i] = (char) (64 - i);
    }
    u.c[0] = 1; u.c[1] = 2; u.c[2] = 3;
    w.x = 1; w.y = a7; w.z = 2;
    guarded = a7;

    if (first3 (a3, 1) != 304) return 1;
    if (mid3 (1, a3, 4) != 300) return 2;
    if (last3 (2, a3) != 305) return 3;
    if (first5 (a5, 1) != (int) 50000L + 6) return 4;
    if (mid5 (1, a5, 6) != (int) 50000L) return 5;
    if (last5 (2, a5) != (int) 50000L + 7) return 6;
    if (first6 (a6, 4) != 10) return 7;
    if (first7 (a7, 6) != 70) return 8;
    if (mid7 (100000L, a7, 4) != (int) 100000L + 60) return 9;
    if (last7 (1, a7) != 65) return 10;
    if (first9 (a9, 1) != 1010) return 11;
    if (last9 (2, a9) != 1011) return 12;
    if (first64 (a64, 1) != sum (a64.c, 64) + 1) return 13;
    if (mid64 (5, a64, 2) != sum (a64.c, 64) + 3) return 14;
    if (firstu (u, 4) != 10) return 15;
    if (two (a5, a7) != (int) 50000L + 5 + 64) return 16;
    if (only7 (a7) != 64) return 17;
    if (nested (w, 1) != 68) return 18;

    /* the caller's copies are untouched */
    if (clob7 (a7) != 1099 || a7.a != 10 || a7.d != 4) return 19;
    if (clob64 (1, a64) != 4 || a64.c[0] != 1 || a64.c[63] != 64) return 20;

    /* from "*p", an element by a variable index, a member, a "?:" */
    p7 = &b7;
    if (only7 (*p7) != 11) return 21;
    g7[0] = a7; g7[1] = b7; g7[2] = a7;
    i = 1;
    if (only7 (g7[i]) != 11) return 22;
    if (last7 (3, g7[i + 1]) != 67) return 23;
    if (only7 (w.y) != 64) return 24;
    if (only7 (i ? b7 : a7) != 11) return 25;
    if (only7 (i - 1 ? b7 : a7) != 64) return 26;
    if (first64 (i ? g64 : a64, 0) != sum (g64.c, 64)) return 27;

    /* variadic, and no prototype */
    if (va (1, a5, 2, a7, a3) != 1 + (int) 50000L + 5 + 2 + 64 + 303) return 28;
    if (vafirst (b7, 7) != 18) return 29;
    if (kr (a7, 6) != 70) return 30;
    if (kr2 (3, a5) != (int) 50000L + 8) return 31;

    /* through a pointer */
    if (fp7 (a7, 1) != 65) return 32;
    if (fp64 (5, a64, 2) != sum (a64.c, 64) + 3) return 33;

    /* a call in another call's arguments, and in a variadic one's */
    if (mid7 (only7 (b7), a7, (char) first5 (a5, 0)) != 11 + 64 - (char) ((int) 50000L + 5)) return 34;
    if (va (only7 (a7), a5, first7 (b7, 1), b7, a3) != 64 + (int) 50000L + 5 + 12 + 11 + 303) return 35;

    if (lat3 (a3, 1) != 304 || lat5 (2, a5) != (int) 50000L + 7) return 37;

    /* nothing around the caller's object written */
    if (only7 (guarded) != 64 || before != 0x11 || after != 0x22) return 36;
    return 42;
}

static int lat3 (struct s3 s, int i) { return s.a + s.b + i; }
static int lat5 (int i, struct s5 s) { return (int) s.a + s.b + i; }

int kr (s, i)
    struct s7 s;
    int i;
{
    return s.a + s.b + s.c + s.d + i;
}

int kr2 (i, s)
    int i;
    struct s5 s;
{
    return (int) s.a + s.b + i;
}
