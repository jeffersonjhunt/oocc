/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5, where units 3 and 4 meet: frames over 255 bytes (oocc#16) with structs passed and returned by value of
** any size (oocc#17). A function with a frame over 255 bytes returns a struct of 9 bytes (its hidden address, at the
** frame's far end, read past 255) and takes structs of 7 and 64 bytes by value (their slots past 255, read and
** written there; one is a variadic function's); its caller, with a frame over 255 bytes too, copies arguments from
** locals past 255 into the argument area, has its result's space (a temporary above its locals) past 255, initialises
** a local from a call and from a braced list with a computed element, and declares one after statements past 255.
** A wrong one prints its line; all right: 42. expect: 42 */

#include <stdarg.h>
#include <stdio.h>

static int bad;

#define CK(e) do { if (!(e)) { printf ("line %d\n", __LINE__); bad = 1; } } while (0)

struct s7 { int a, b, c; char d; };
struct s9 { long l, m; char c; };
struct s64 { char c[64]; };

static struct s9 big (struct s7 s, int k, struct s64 t)
{
    char pad[300];
    struct s9 r;
    int i;
    for (i = 0; i < 300; ++i) {
        pad[i] = (char) i;
    }
    s.a += k;                   /* the copy, past 255, written */
    t.c[63] += 1;
    r.l = s.a + s.b + s.c + s.d + pad[299];
    r.m = t.c[0] + t.c[63];
    r.c = (char) (pad[1] + k);
    return r;                   /* through the hidden address, past 255 */
}

static struct s9 vbig (int n, ...)
{
    char pad[280];
    va_list ap;
    struct s7 s;
    struct s9 r;
    pad[0] = 1;
    pad[279] = 2;
    va_start (ap, n);
    s = va_arg (ap, struct s7);
    va_end (ap);
    r.l = s.a + s.d + n + pad[0];
    r.m = pad[279];
    r.c = s.d;
    return r;
}

static int caller (int k)
{
    struct s7 s;                /* declared first: furthest from S */
    struct s64 t;
    char pad[260];
    struct s9 r;
    int i;
    s.a = 1; s.b = 2; s.c = 3; s.d = 4;
    for (i = 0; i < 64; ++i) {
        t.c[i] = (char) i;
    }
    pad[0] = 0;
    pad[259] = (char) k;
    r = big (s, k, t);
    CK (r.l == 1 + k + 2 + 3 + 4 + (char) 299);
    CK (r.m == 0 + 64);
    CK (r.c == (char) (1 + k));
    CK (s.a == 1 && t.c[63] == 63);         /* the caller's copies untouched */
    CK (big (s, 1, t).c == 2);
    r = vbig (5, s);
    CK (r.l == 1 + 4 + 5 + 1 && r.m == 2 && r.c == 4);
    struct s9 d = big (s, pad[259], t);     /* after statements, from a call */
    CK (d.c == (char) (1 + k));
    struct s7 e = { k, pad[259], 3, 4 };    /* a computed element */
    CK (e.a == k && e.b == (char) k && e.d == 4);
    return pad[0] + r.c;
}

int main (void)
{
    CK (caller (7) == 4);
    return bad ? 1 : 42;
}
