/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#176: C99's _Bool, and <stdbool.h>'s bool, which is it. Every conversion to it gives 0 or 1, the value
** compared with 0 (C99 6.3.1.2): by assignment, initialisation, argument, return and cast, from integers of every
** width, pointers and enums; ++ makes it 1 and -- flips it; a _Bool bit-field holds 0 or 1 the same way; sizeof is 1.
** With cc65's typedef of unsigned char, a store kept the low byte: bool b = 256 was false. test/oocc/run.sh runs this
** file as every c/ test, and checks that storeb(), a comparison stored into a bool, is the same code as storec(),
** stored into an unsigned char: a value already 0 or 1 costs nothing more. Each check that fails returns its own
** number. expect: 0 */

#include <stdbool.h>

_Static_assert (sizeof (_Bool) == 1, "_Bool is one byte");
_Static_assert (sizeof (bool) == 1, "bool is _Bool");
_Static_assert ((bool) 256 == 1 && (bool) 0x10000L == 1 && (bool) 0 == 0, "constants");
_Static_assert ((_Bool) -1 == 1 && (_Bool) 0.5 == 1 && (_Bool) 0.0 == 0, "negative and floating constants");

enum colour { red, green, blue = 0x100 };

struct flags {
    bool a : 1;
    unsigned n : 3;
    bool b : 1;
};

static bool gb = 256;                   /* a static's initialiser, folded */
static bool gl = 0x10000L;
static char obj;
static bool gp = &obj;                  /* an address constant */
static struct flags gf = { 2, 5, 0x100 };
static bool garr[4] = { 2, 0, 0x100, -1 };

/* volatile, so that each value goes through memory and nothing is folded */
static volatile int vi;
static volatile long vl;
static volatile unsigned char vc;
static volatile enum colour ve;
static char* volatile vp;
#ifdef __OOCC_LARGE__
static long* volatile vlp;
#endif
static void (*volatile vfp) (void);

bool flag;
unsigned char cflag;

/* checked by run.sh against each other: the same code but for the names */
void storeb (int x, int y) { flag = x < y; }
void storec (int x, int y) { cflag = x < y; }

static int takes (bool b) { return b; }
static bool gives (int i) { return i; }
static bool givesl (long l) { return l; }
static bool givesp (char* p) { return p; }
static void nothing (void) { }

int main (void)
{
    bool b;
    _Bool c = 256;                      /* a local's initialiser */
    struct flags f;
    struct flags* pf = &f;
    bool* pb = &b;
    int n;

    if (gb != 1 || gl != 1 || gp != 1) return 1;
    if (gf.a != 1 || gf.n != 5 || gf.b != 1) return 2;
    if (c != 1) return 3;
    if (garr[0] != 1 || garr[1] != 0 || garr[2] != 1 || garr[3] != 1) return 4;
    {
        bool larr[3] = { 0x200, 0, 0x10000L };
        if (larr[0] != 1 || larr[1] != 0 || larr[2] != 1) return 5;
    }

    /* assignment, from each width */
    vi = 256;      b = vi;  if (b != 1) return 10;
    vi = 0;        b = vi;  if (b != 0) return 11;
    vi = -1;       b = vi;  if (b != 1) return 12;
    vl = 0x10000L; b = vl;  if (b != 1) return 13;
    vl = 0;        b = vl;  if (b != 0) return 14;
    vl = -0x7FFFFFFFL - 1; b = vl; if (b != 1) return 15;
    vc = 0x80;     b = vc;  if (b != 1) return 16;
    ve = blue;     b = ve;  if (b != 1) return 17;
    ve = red;      b = ve;  if (b != 0) return 18;
    vp = &obj;     b = vp;  if (b != 1) return 19;
    vp = 0;        b = vp;  if (b != 0) return 20;
#ifdef __OOCC_LARGE__
    /* a pointer whose low word is 0, in bank 1: all 24 bits are tested */
    vlp = (long*) 0x10000L; b = vlp; if (b != 1) return 21;
#endif
    vfp = nothing; b = vfp; if (b != 1) return 22;
    b = 256;                if (b != 1) return 23;
    b = 0x10000L;           if (b != 1) return 24;
    b = &obj;               if (b != 1) return 25;

    /* the value stored is the value of the assignment */
    vi = 512;
    if ((b = vi) != 1) return 26;

    /* cast, argument and return */
    vi = 0x200;
    if ((bool) vi != 1 || (_Bool) vi + (_Bool) vi != 2) return 30;
    if (takes (vi) != 1) return 31;
    vl = 0x10000L;
    if (takes (vl) != 1) return 32;
    if (gives (0x100) != 1 || gives (0) != 0) return 33;
    if (givesl (0x10000L) != 1 || givesl (0) != 0) return 34;
    if (givesp (&obj) != 1 || givesp (0) != 0) return 35;

    /* ++ makes it 1, -- flips it, pre and post */
    b = 1; ++b; if (b != 1) return 40;
    b = 0; b++; if (b != 1) return 41;
    b = 1; if (b++ != 1 || b != 1) return 42;
    b = 1; b--; if (b != 0) return 43;
    b = 0; b--; if (b != 1) return 44;
    b = 0; if (--b != 1) return 45;
    b = 1; if (b-- != 1 || b != 0) return 46;
    *pb = 0; ++*pb; if (b != 1) return 47;
    *pb = 1; (*pb)--; if (b != 0) return 48;

    /* compound assignment: the result, in the promoted type, made 0 or 1 */
    b = 0; b += 0x100;      if (b != 1) return 50;
    b = 0; b += 0x10000L;   if (b != 1) return 51;
    b = 1; b <<= 8;         if (b != 1) return 52;
    b = 1; b -= 1;          if (b != 0) return 53;
    b = 1; b &= 2;          if (b != 0) return 54;
    b = 0; b |= 0x100;      if (b != 1) return 55;
    vi = 0x300;
    b = 0; b += vi;         if (b != 1) return 56;
    b = 1; b ^= vi;         if (b != 1) return 57;

    /* through a pointer */
    vi = 0x400;
    *pb = vi;               if (b != 1) return 60;

    /* bit-fields */
    f.a = 0; f.n = 0; f.b = 0;
    f.a = 2;                if (f.a != 1 || f.n != 0 || f.b != 0) return 70;
    vi = 0x100;
    f.b = vi;               if (f.b != 1 || f.n != 0 || f.a != 1) return 71;
    pf->a = 0;              if (f.a != 0 || f.b != 1) return 72;
    pf->a++;                if (f.a != 1) return 73;
    f.a++;                  if (f.a != 1) return 74;
    f.b--;                  if (f.b != 0 || f.a != 1) return 75;
    f.b--;                  if (f.b != 1) return 76;
    f.a = 0; f.a += 2;      if (f.a != 1) return 77;
    f.a |= 0x100;           if (f.a != 1 || f.n != 0) return 78;
    vl = 0x10000L;
    f.b = 0; f.b = vl;      if (f.b != 1) return 79;

    /* comparisons and the logical operators, already 0 or 1 */
    vi = 3;
    b = vi > 2;             if (b != 1) return 80;
    b = !vi;                if (b != 0) return 81;
    b = vi && vi;           if (b != 1) return 82;
    b = vi || 0;            if (b != 1) return 83;
    b = -(vi > 2);          if (b != 1) return 84;  /* -1, not 0 or 1 */
    b = (vi > 2) + 1;       if (b != 1) return 85;
    b = vi ? 0x100 : 0;     if (b != 1) return 86;
    b = f.n;                if (b != 0) return 87;
    f.n = 4; b = f.n;       if (b != 1) return 88;
    b = f.a;                if (b != 1) return 89;

    /* storeb() and storec() */
    storeb (1, 2);          if (flag != 1) return 90;
    storeb (2, 1);          if (flag != 0) return 91;
    storec (1, 2);          if (cflag != 1) return 92;

    /* promotion: _Bool is an unsigned integer that promotes to int */
    b = 1;
    n = b + b;              if (n != 2) return 95;
    n = -b;                 if (n != -1) return 96;

    return 0;
}
