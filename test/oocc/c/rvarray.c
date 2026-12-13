/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, H2 (plans/rvalue-addr.md): an array member of a struct or union of 1, 2 or 4 bytes that is no lvalue, from a
** "?:" or a call. Such a struct is carried in A (and X), and its array member was indexed as if that value were its
** address (UPSTREAM-BUGS.md). Natively, the struct is put in a temporary on the stack, whose address is the array's
** base: in the large model a bank 0 address (spec/abi-65816.md 9.3). The temporary lives until the end of its full
** expression (oocc#8, J4: rvreuse.c), through any call in it, so a pointer to it may be passed to a function.
** Checked: signed char[1], char[1] and char[3] after a char, char[4], int[1], int[2] and a union's char[4] beside a
** long, and a 3-byte struct member of a 4-byte struct (carried by its address: its members were read from the value);
** read by a constant and by a variable index, through a pointer passed to a function (also a recursive one and a
** variadic one), two in one expression, in a "?:"'s arm, after "&&", in a loop, and in a function whose arguments are
** read after it, also by an asm statement. A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before the fix (main 884e97770), both models, plain and -O: it stopped at the
** copy of the 3-byte member to t3 ("Internal compiler error: Unknown address type"); without that, 50 of the 53
** checks failed: all but the char member beside it (.x), there as a control, the asm statement's argument (no
** temporaries moved it then) and the unevaluated ones.
** expect: 42 */

#include <stdio.h>
#include <stdarg.h>

struct c1 { signed char a[1]; };
struct c2 { char x; unsigned char a[1]; };
struct c4o { char x; unsigned char a[3]; };
struct c4 { unsigned char a[4]; };
struct i1 { int a[1]; };
struct i2 { int a[2]; };
union u4 { unsigned long l; unsigned char b[4]; };
struct in3 { signed char a; unsigned char b[2]; };   /* carried by its address */
struct o4 { unsigned char x; struct in3 in; };

static struct c1 C1a = { { -5 } }, C1b = { { 9 } };
static struct c2 C2a = { 1, { 0xF2 } }, C2b = { 2, { 3 } };
static struct c4o C4oa = { 1, { 0x73, 0x84, 0x95 } }, C4ob = { 2, { 3, 4, 5 } };
static struct c4 C4a = { { 1, 2, 3, 0xFE } }, C4b = { { 5, 6, 7, 8 } };
static struct i1 I1a = { { -1234 } }, I1b = { { 77 } };
static struct i2 I2a = { { 0x1234, -2 } }, I2b = { { 5, 6 } };
static struct o4 O4a = { 1, { -2, { 3, 0xF4 } } }, O4b = { 5, { 6, { 7, 8 } } };

static volatile int one = 1, zero = 0;
static int bad;

static void chk(long got, long want, int line)
{
    if (got != want) {
        printf("line %d: %ld, expected %ld\n", line, got, want);
        bad = 1;
    }
}

static struct c4 fc4(int k) { struct c4 s; s.a[0] = k; s.a[1] = k + 1; s.a[2] = k + 2; s.a[3] = k + 3; return s; }
static struct i2 fi2(int k) { struct i2 s; s.a[0] = k; s.a[1] = -k; return s; }
static struct c1 fc1(signed char c) { struct c1 s; s.a[0] = c; return s; }
static union u4 mk(unsigned long v) { union u4 u; u.l = v; return u; }

static int rd(const unsigned char* p, int i) { return p[i]; }
static int rdi(const int* p, int i) { return p[i]; }

/* Reads p after a call that pushes and uses the stack below it */
static int sum4(int pad, const unsigned char* p, long more)
{
    int s = rd(p, 0) + rd(p, 1) + rd(p, 2) + rd(p, 3);
    return s + pad + (int) more;
}

static int sumv(int n, ...)
{
    va_list ap;
    int s = 0;
    va_start(ap, n);
    while (n-- > 0) {
        const unsigned char* p = va_arg(ap, const unsigned char*);
        s += p[0] + p[3];
    }
    va_end(ap);
    return s;
}

/* Each level's temporary is its own */
static int rec(int n, const unsigned char* up)
{
    int here;
    if (n == 0) {
        return up[3];
    }
    here = rec(n - 1, fc4(n * 10).a);
    return here + up[0] + fc4(n).a[1];
}

/* Its arguments are read after the temporary is made */
static long args(int a, long b, int c)
{
    int x = (one ? C4a : C4b).a[c];
    return x + a + b + c;
}

#ifdef __OOCC__
/* An asm statement's offset of an argument (%o), past the temporaries */
static int viaasm;
static int asmarg(int a, int b)
{
    int x = (one ? C4a : C4b).a[1];
    asm("lda %o,s", b);
    asm("sta %v", viaasm);
    return x + a;
}
#endif

int main(void)
{
    int i, s;
    int k1 = 1, k2 = 2, k3 = 3;
    struct c4 t4;
    struct in3 t3;

    /* A constant index */
    chk((one ? C1a : C1b).a[0], -5, __LINE__);
    chk((zero ? C1a : C1b).a[0], 9, __LINE__);
    chk((one ? C2a : C2b).a[0], 0xF2, __LINE__);
    chk((zero ? C2a : C2b).a[0], 3, __LINE__);
    chk((one ? C4oa : C4ob).a[1], 0x84, __LINE__);
    chk((zero ? C4oa : C4ob).a[2], 5, __LINE__);
    chk((one ? C4a : C4b).a[2], 3, __LINE__);
    chk((one ? C4a : C4b).a[3], 0xFE, __LINE__);
    chk((zero ? C4a : C4b).a[0], 5, __LINE__);
    chk((one ? I1a : I1b).a[0], -1234, __LINE__);
    chk((one ? I2a : I2b).a[0], 0x1234, __LINE__);
    chk((one ? I2a : I2b).a[1], -2, __LINE__);
    chk((zero ? I2a : I2b).a[1], 6, __LINE__);
    chk(fc4(40).a[2], 42, __LINE__);
    chk(fi2(300).a[1], -300, __LINE__);
    chk(fc1(-7).a[0], -7, __LINE__);
    chk(mk(0x11223344UL).b[0], 0x44, __LINE__);
    chk(mk(0x11223344UL).b[3], 0x11, __LINE__);
    chk(mk(0xA0B0C0D0UL).b[1] + mk(0xA0B0C0D0UL).b[2], 0xC0 + 0xB0, __LINE__);

    /* A variable index */
    chk((one ? C4a : C4b).a[k3], 0xFE, __LINE__);
    chk((zero ? C4a : C4b).a[k1], 6, __LINE__);
    chk((one ? C4oa : C4ob).a[k1], 0x84, __LINE__);
    chk((one ? I2a : I2b).a[k1], -2, __LINE__);
    chk(fc4(9).a[k2], 11, __LINE__);
    chk(fi2(-8).a[k1], 8, __LINE__);
    chk(mk(0x55667788UL).b[k2], 0x66, __LINE__);
    chk(*((one ? C4a : C4b).a + k2), 3, __LINE__);
    chk(*(&(one ? C4a : C4b).a[1] + 1), 3, __LINE__);

    /* Through a pointer passed to a function */
    chk(rd((one ? C4a : C4b).a, 1), 2, __LINE__);
    chk(rd(fc4(20).a, 3), 23, __LINE__);
    chk(rd(mk(0x01020304UL).b, 2), 2, __LINE__);
    chk(rdi((one ? I2a : I2b).a, 1), -2, __LINE__);
    chk(rdi(fi2(77).a, 0), 77, __LINE__);
    chk(sum4(100, (zero ? C4a : C4b).a, 1000L), 1126, __LINE__);
    chk(sum4(k1, fc4(1).a, k2), 1 + 2 + 3 + 4 + 1 + 2, __LINE__);
    chk(sumv(2, (one ? C4a : C4b).a, fc4(10).a), 1 + 0xFE + 10 + 13, __LINE__);
    chk(rec(3, fc4(5).a), 8 + 10 + 20 + 30 + 4 + 3 + 2, __LINE__);
    chk(args(1000, 70000L, 2), 1000 + 70000L + 2 + 3, __LINE__);
#ifdef __OOCC__
    chk(asmarg(10, 0x4321), 12, __LINE__); chk(viaasm, 0x4321, __LINE__);
#endif

    /* Two in one expression; in an arm; after && */
    chk((one ? C4a : C4b).a[0] * 100 + fc4(7).a[1], 108, __LINE__);
    chk((zero ? fc4(1).a : (one ? C4b : C4a).a)[2], 7, __LINE__);
    chk((one ? fc4(1).a : (one ? C4b : C4a).a)[2], 3, __LINE__);
    chk(one && (one ? C4a : C4b).a[2] == 3, 1, __LINE__);
    chk(zero || fc4(4).a[k1] != 5, 0, __LINE__);

    /* A struct of 3 bytes in one of 4, and the value of an assignment */
    chk((one ? O4a : O4b).in.a, -2, __LINE__);
    chk((one ? O4a : O4b).in.b[1], 0xF4, __LINE__);
    chk((zero ? O4a : O4b).in.b[k1], 8, __LINE__);
    chk((one ? O4a : O4b).x, 1, __LINE__);            /* right before the fix too */
    t3 = (zero ? O4a : O4b).in;
    chk(t3.a + t3.b[0], 13, __LINE__);
    chk((t4 = C4a).a[2], 3, __LINE__);
    chk(rd((t4 = C4b).a, k3), 8, __LINE__);

    /* Unevaluated: sizeof, a dead arm */
    chk(sizeof((one ? C4a : C4b).a) + sizeof((one ? C4a : C4b).a[1]) + (0 ? (one ? C4a : C4b).a[1] : 7), 4 + 1 + 7,
        __LINE__);

    /* In a loop */
    s = 0;
    for (i = 0; i < 4; ++i) {
        s += (one ? C4a : C4b).a[i] + fc4(i).a[i];
    }
    chk(s, 1 + 2 + 3 + 0xFE + 0 + 2 + 4 + 6, __LINE__);

    return bad? 1 : 42;
}
