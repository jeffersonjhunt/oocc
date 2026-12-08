/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, struct rvalues (plans/struct-rvalue.md, N4 (a)): a member of a struct that is no lvalue, read. A struct of 1,
** 2 or 4 bytes is carried as a basic type, and its member was taken by a shift down that left its neighbours above
** it: (one ? G1 : G2).a, an unsigned char of a 2-byte struct, read 0x6c18 for 0x18; a signed char wasn't extended;
** and a bit-field was shifted and masked, then shifted again by its load (UPSTREAM-BUGS.md). Structs of 1, 2, 3, 4, 5
** and 8 bytes (3, 5 and 8 are carried by their address, IsStructByAddr), with members of the types unsigned char,
** signed char holding a negative value, int and a bit-field (signed and unsigned, an unsigned long one), from a
** "?:", a function's result (1, 2 and 4 bytes: cc65 returns no other struct), an assignment's value and a comma's
** result. Each member read is compared with the same member read from the named struct, as a long argument, and a
** few as an int compared, a condition and a return. A wrong one prints its line; all right: 42.
** Seen to fail against the compiler before the fix (main abff4c2a2), both models, plain and -O: 64 checks. Every char
** member of the 2- and 4-byte structs from a "?:", a call and an assignment, most of their bit-fields (all but two of
** the 4-byte struct's, whose shifts happened to land them right), and the locals' "?:" and five of the other uses; of
** the 1-byte structs, the unsigned char from a "?:" and a call (a "?:" loads it as a signed char: 0xE7 was 0xFFE7),
** the signed char from an assignment (-128 was 0x80), and the bit-fields. The int members, the 3-, 5- and 8-byte
** structs and the comma's results passed.
** expect: 42 */

#include <stdio.h>

struct s1u { unsigned char a; };
struct s1s { signed char a; };
struct s1b { unsigned a : 3; signed b : 5; };
struct s2 { unsigned char a; signed char b; };
struct s2i { int a; };
struct s2b { unsigned a : 5; signed b : 6; unsigned c : 5; };
struct s3 { signed char a; int b; };
struct s3c { unsigned char a; signed char b; unsigned char c; };
struct s4 { unsigned char a; signed char b; int c; };
struct s4c { signed char a; unsigned char b; signed char c; unsigned char d; };
struct s4b { unsigned a : 3; signed b : 9; unsigned c : 12; signed d : 8; };
struct s4l { unsigned long a : 20; signed long b : 12; };
struct s5 { int a; unsigned char b; signed char c; unsigned d : 4; signed e : 4; };
struct s8 { unsigned a : 7; signed b : 9; int i; signed char c; unsigned char u; int j; };

static struct s1u s1u1 = { 0xE7 }, s1u2 = { 0x19 }, s1ut;
static struct s1s s1s1 = { -3 }, s1s2 = { -128 }, s1st;
static struct s1b s1b1 = { 5, -11 }, s1b2 = { 7, 15 }, s1bt;
static struct s2 s21 = { 0x18, -2 }, s22 = { 0xFF, -128 }, s2t;
static struct s2i s2i1 = { -1111 }, s2i2 = { 0x7EDC }, s2it;
static struct s2b s2b1 = { 31, -32, 17 }, s2b2 = { 1, 31, 30 }, s2bt;
static struct s3 s31 = { -5, -12345 }, s32 = { 100, 23456 }, s3t;
static struct s3c s3c1 = { 0xC3, -100, 0x80 }, s3c2 = { 1, 2, 3 }, s3ct;
static struct s4 s41 = { 0x9A, -77, -30000 }, s42 = { 3, 4, 5 }, s4t;
static struct s4c s4c1 = { -1, 0xFE, -128, 0x81 }, s4c2 = { 5, 6, 7, 8 }, s4ct;
static struct s4b s4b1 = { 6, -200, 0xABC, -99 }, s4b2 = { 1, 255, 0xFFF, 127 }, s4bt;
static struct s4l s4l1 = { 0xFEDCBL, -1000L }, s4l2 = { 0x12345L, 2047L }, s4lt;
static struct s5 s51 = { -2222, 0xF0, -16, 13, -7 }, s52 = { 1, 2, 3, 4, 5 }, s5t;
static struct s8 s81 = { 99, -222, -31000, -66, 0xEE, 12345 }, s82 = { 1, 2, 3, 4, 5, 6 }, s8t;

static volatile int one = 1, zero = 0;
static int n;
static int bad;

static struct s1u fs1u(void) { return one ? s1u1 : s1u2; }
static struct s1s fs1s(void) { return one ? s1s1 : s1s2; }
static struct s1b fs1b(void) { return one ? s1b1 : s1b2; }
static struct s2 fs2(void) { return one ? s21 : s22; }
static struct s2i fs2i(void) { return one ? s2i1 : s2i2; }
static struct s2b fs2b(void) { return one ? s2b1 : s2b2; }
static struct s4 fs4(void) { return one ? s41 : s42; }
static struct s4c fs4c(void) { return one ? s4c1 : s4c2; }
static struct s4b fs4b(void) { return one ? s4b1 : s4b2; }
static struct s4l fs4l(void) { return one ? s4l1 : s4l2; }

static void chk(long got, long want, int line)
{
    if (got != want) {
        printf("line %d: %lx, not %lx\n", line, got, want);
        bad = 1;
    }
}

/* Each member from a "?:" (either way), an assignment's value and a comma's result */
#define Q(S, m)   chk((one ? S##1 : S##2).m, (S##1).m, __LINE__); chk((zero ? S##1 : S##2).m, (S##2).m, __LINE__); \
                  chk((S##t = S##2).m, (S##2).m, __LINE__); chk((++n, S##1).m, (S##1).m, __LINE__)
/* and a function's result */
#define F(S, m)   Q(S, m); chk(f##S().m, (S##1).m, __LINE__)

static int b2c(void) { return (one ? s2b1 : s2b2).b; }
static int s4cc(void) { return fs4c().c; }

int main(void)
{
    struct s4c l1 = { -9, 0xF7, 0x7F, -100 }, l2 = { 0, 0, 0, 0 };

    F(s1u, a);
    F(s1s, a);
    F(s1b, a); F(s1b, b);
    F(s2, a); F(s2, b);
    F(s2i, a);
    F(s2b, a); F(s2b, b); F(s2b, c);
    Q(s3, a); Q(s3, b);
    Q(s3c, a); Q(s3c, b); Q(s3c, c);
    F(s4, a); F(s4, b); F(s4, c);
    F(s4c, a); F(s4c, b); F(s4c, c); F(s4c, d);
    F(s4b, a); F(s4b, b); F(s4b, c); F(s4b, d);
    F(s4l, a); F(s4l, b);
    Q(s5, a); Q(s5, b); Q(s5, c); Q(s5, d); Q(s5, e);
    Q(s8, a); Q(s8, b); Q(s8, i); Q(s8, c); Q(s8, u); Q(s8, j);

    /* Locals as the "?:"'s operands */
    chk((one ? l1 : l2).a, l1.a, __LINE__); chk((one ? l1 : l2).b, l1.b, __LINE__);
    chk((one ? l1 : l2).c, l1.c, __LINE__); chk((one ? l1 : l2).d, l1.d, __LINE__);

    /* Other uses: an int compared, a condition, a return, arithmetic */
    if ((one ? s21 : s22).a != 0x18) chk(0, 1, __LINE__);
    if (fs2().b != -2) chk(0, 1, __LINE__);
    if ((s4ct = s4c1).b != 0xFE) chk(0, 1, __LINE__);
    if (!(zero ? s21 : s22).a) chk(0, 1, __LINE__);
    if ((one ? s1b1 : s1b2).b >= 0) chk(0, 1, __LINE__);
    if (fs4b().d + 99 != 0) chk(0, 1, __LINE__);
    chk(b2c(), -32, __LINE__);
    chk(s4cc(), -128, __LINE__);
    chk((one ? s4c1 : s4c2).a * 3 + (one ? s4c1 : s4c2).d, -3 + 0x81, __LINE__);

    return bad? 1 : 42;
}
