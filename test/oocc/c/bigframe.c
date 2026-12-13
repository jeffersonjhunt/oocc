/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#16, frames over 255 bytes (spec/abi-65816.md section 6): n,s reaches 255 bytes from S, and an operand further
** away is reached through its address, made by TSC, CLC, ADC #n into a pseudo-register. Frames of locals of 254, 255,
** 256 and 1,000 bytes, the scalars at the frame's far end (the first local declared is furthest from S) and the
** arguments past it: each read, stored, stepped (++, --, +=, -=, a pointer's step), compared, its address taken and
** stored through, a struct copied across the boundary both ways (4 bytes as a long, 8 by its address), a char added
** to a constant, and passed to a variadic function, where the call's frame of arguments, its size put in at its end,
** moves an operand past 255 that was within it (as an argument past a frame of temporaries does: tmpargs). Then a
** call with 260 bytes of variadic arguments, a struct temporary past 255 (H2's), and a recursive function of a
** 300-byte frame. A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before (main f7c9c6420), both models, plain and -O: refused ("a local more than
** 255 bytes from the stack pointer").
** expect: 42 */

#include <stdarg.h>
#include <stdio.h>

static int bad;

#define CK(e) do { if (!(e)) { printf ("line %d\n", __LINE__); bad = 1; } } while (0)

struct S4 { int a; int b; };
struct S8 { long a; long b; };
struct c4 { unsigned char a[4]; };

static char gbuf[300];

static int vsum (int n, ...)
{
    va_list ap;
    int t = 0;
    va_start (ap, n);
    while (n-- > 0) {
        t += va_arg (ap, int);
    }
    va_end (ap);
    return t;
}

static long lsum (int n, ...)
{
    va_list ap;
    long t = 0;
    va_start (ap, n);
    while (n-- > 0) {
        t += va_arg (ap, long);
    }
    va_end (ap);
    return t;
}

static struct c4 mk4 (unsigned char v)
{
    struct c4 r;
    r.a[0] = v;
    r.a[1] = v + 1;
    r.a[2] = v + 2;
    r.a[3] = v + 3;
    return r;
}

/* The locals named, then pad to make the frame N bytes; t8 and i last, nearest S */
#define NAMED   (4 + 2 + 4 + 1 + 8 + sizeof (char*) + 8 + 2)

#define FRAME(NAME, N)                                                          \
static int NAME (int a, long b, char c)                                         \
{                                                                               \
    struct S4 s4;                                                               \
    int x;                                                                      \
    long l;                                                                     \
    char ch;                                                                    \
    struct S8 s8;                                                               \
    char* p;                                                                    \
    char pad[N - NAMED];                                                        \
    struct S8 t8;                                                               \
    int i = 1;                                                                  \
    (void) i;                                                                   \
    x = a;                                                                      \
    l = b;                                                                      \
    ch = c;                                                                     \
    CK (x == 1000 && l == 100000L && ch == 'c');                                \
    pad[0] = 1;                                                                 \
    pad[sizeof (pad) - 1] = 2;                                                  \
    x += 5;                                                                     \
    l += b;                                                                     \
    l -= 1;                                                                     \
    ch += 2;                                                                    \
    CK (x == 1005 && l == 199999L && ch == 'e');                                \
    x++;                                                                        \
    ++l;                                                                        \
    l++;                                                                        \
    --ch;                                                                       \
    CK (x == 1006 && l == 200001L && ch == 'd');                                \
    CK (x > a && x >= 1006 && x < 1007 && l > b && l != 0 && ch != 0);          \
    CK (!(x < a) && !(l < b) && !(ch == 'c'));                                  \
    a -= 1;                                                                     \
    b += 1;                                                                     \
    c++;                                                                        \
    CK (a == 999 && b == 100001L && c == 'd');                                  \
    x = 1000 + ch;                                                              \
    CK (x == 1100);                                                             \
    p = &ch;                                                                    \
    *p = 'z';                                                                   \
    CK (ch == 'z');                                                             \
    *(int*) &x = 77;                                                            \
    *(long*) &l = 123456L;                                                      \
    CK (x == 77 && l == 123456L);                                               \
    p = gbuf;                                                                   \
    p += x;                                                                     \
    p++;                                                                        \
    p -= 2;                                                                     \
    CK (p == gbuf + 76);                                                        \
    s4.a = x;                                                                   \
    s4.b = -3;                                                                  \
    s8.a = l;                                                                   \
    s8.b = b;                                                                   \
    t8 = s8;                                                                    \
    CK (t8.a == 123456L && t8.b == 100001L);                                    \
    t8.b = 5;                                                                   \
    s8 = t8;                                                                    \
    CK (s8.a == 123456L && s8.b == 5);                                          \
    {                                                                           \
        struct S4 u;                                                            \
        u = s4;                                                                 \
        CK (u.a == 77 && u.b == -3);                                            \
        u.b = 4;                                                                \
        s4 = u;                                                                 \
    }                                                                           \
    CK (s4.b == 4);                                                             \
    CK (vsum (4, x, ch, (int) l, a) == 77 + 'z' + (int) 123456L + 999);         \
    CK (lsum (3, l, b, (long) x) == 123456L + 100001L + 77);                    \
    CK (mk4 (ch).a[i] == 'z' + 1);                                              \
    CK (pad[0] == 1 && pad[sizeof (pad) - 1] == 2);                             \
    return x + ch;                                                              \
}

FRAME (f254, 254)
FRAME (f255, 255)
FRAME (f256, 256)
FRAME (f1000, 1000)

/* A frame of temporaries (H2's, mk4's results) makes the arguments' distance
** from S known only at the function's end: a, b and c pass 255 then
*/
static int tmpargs (int a, long b, char c)
{
    char pad[242];
    int i = 2;
    pad[0] = 3;
    CK (mk4 (1).a[i] == 3 && mk4 (5).a[i] == 7);
    CK (a == 1000 && b == 100000L && c == 'c');
    a += 1;
    b -= 1;
    c = 'q';
    CK (a == 1001 && b == 99999L && c == 'q' && pad[0] == 3);
    return a;
}

/* A call without a prototype of 130 int arguments, 260 bytes: built in a frame
** of arguments, the first ones put past 255; and read by the callee past 255
*/
static int many ();
#define X10 x, x + 1, x, x, x, x, x, x, x, x
static int manyargs (int x)
{
    return many (X10, X10, X10, X10, X10, X10, X10, X10, X10, X10, X10, X10, X10);
}
#define P10(n) int n##0, int n##1, int n##2, int n##3, int n##4, int n##5, int n##6, int n##7, int n##8, int n##9
static int many (P10 (a), P10 (b), P10 (c), P10 (d), P10 (e), P10 (f), P10 (g), P10 (h), P10 (i), P10 (j),
                 P10 (k), P10 (l), P10 (m))
{
    return a0 + a1 + b1 + l9 + m0 + m1 + m9;
}

static int rec (int n)
{
    int v = n;
    char big[300];
    int r = 0;
    big[0] = (char) n;
    big[299] = (char) (n + 1);
    if (n > 0) {
        r = rec (n - 1);
    }
    CK (v == n && big[0] == n && big[299] == n + 1);
    return r + v;
}

int main (void)
{
    CK (f254 (1000, 100000L, 'c') == 77 + 'z');
    CK (f255 (1000, 100000L, 'c') == 77 + 'z');
    CK (f256 (1000, 100000L, 'c') == 77 + 'z');
    CK (f1000 (1000, 100000L, 'c') == 77 + 'z');
    CK (tmpargs (1000, 100000L, 'c') == 1001);
    CK (manyargs (2) == 2 + 3 + 3 + 2 + 2 + 3 + 2);
    CK (rec (6) == 21);
    return bad? 1 : 42;
}
