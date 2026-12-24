/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#173: enum types' sizes and layout, by default and under --int-enums. test/oocc/run.sh runs this file as every
** c/ test (the default: an enum whose constants fit in a byte is one byte), then again compiled with --int-enums
** -DINT_ENUMS, and through cl65 so, where every enum type is int, two bytes and signed, as 16-bit DOS compilers lay
** enums out. #pragma int-enums changes it for the enums between its push and pop. The sizes and offsets are
** checked at compile time; each check at run time that fails returns its own number. expect: 0 */
#include <stddef.h>

typedef enum {false, true} boolean;
enum sgn {bad = -1, no, yes};
enum wide {a0, a1 = 300};
typedef enum {ac_none, ac_walk, ac_run} activetype;

/* a struct of the three, laid out as a DOS program wrote it to a file */
struct rec {
    boolean b;
    int x;
    activetype a;
};

/* bit-fields of enum type keep their declared width */
struct flags {
    enum sgn s : 2;
    boolean on : 2;
    activetype act : 3;
};

/* an enum only declared here, completed below */
enum later;
static enum later *laterp;
enum later {l0, l1, l2};
static enum later laterv = l2;

/* #pragma int-enums sets it for the enums that follow, and pop restores the command line's */
#pragma int-enums (push, on)
enum pon {p0, p1};
#pragma int-enums (pop)
#pragma int_enums (push, off)
enum poff {q0, q1};
#pragma int-enums (pop)
enum after {r0, r1};

#ifdef INT_ENUMS
#define ESIZE 2
#else
#define ESIZE 1
#endif

/* the types' sizes, at compile time: a wrong one fails the build */
_Static_assert (sizeof (boolean) == ESIZE, "boolean");
_Static_assert (sizeof (enum sgn) == ESIZE, "enum sgn");
_Static_assert (sizeof (enum wide) == 2, "enum wide, 300 a constant, is 2 bytes either way");
_Static_assert (sizeof (activetype) == ESIZE, "activetype");
_Static_assert (sizeof (enum later) == ESIZE && sizeof *laterp == ESIZE, "enum later, completed after its pointer");
/* the constants are int either way */
_Static_assert (sizeof (true) == sizeof (int) && sizeof (bad) == sizeof (int) && sizeof (a1) == sizeof (int),
                "the constants are int");
/* the struct's layout, by sizeof and offsetof: 6 bytes under --int-enums, as DOS's, and 4 by default */
_Static_assert (sizeof (struct rec) == 2 * ESIZE + sizeof (int), "struct rec's size");
_Static_assert (offsetof (struct rec, b) == 0, "rec.b");
_Static_assert (offsetof (struct rec, x) == ESIZE, "rec.x");
_Static_assert (offsetof (struct rec, a) == ESIZE + sizeof (int), "rec.a");
/* the pragma's: on and off between push and pop, then the command line's again */
_Static_assert (sizeof (enum pon) == 2, "enum pon");
_Static_assert (sizeof (enum poff) == 1, "enum poff");
_Static_assert (sizeof (enum after) == ESIZE, "enum after");

/* an enum takes the setting at its closing brace: declared under one setting and completed under the other, it is
** the second's; a typedef made before a flip keeps its type after it; and a pragma after the '}', before the
** declarator, changes only what follows (oocc#173's review, R179-2 and R179-5) */
#pragma int-enums (push, on)
enum fwdon;
#pragma int-enums (pop)
enum fwdon {w0, w1};
#pragma int-enums (push, off)
enum fwdoff;
#pragma int-enums (pop)
enum fwdoff {v0, v1};
typedef enum {t0, t1} early_t;
#pragma int-enums (push, on)
_Static_assert (sizeof (early_t) == ESIZE, "early_t, made before the flip to on");
#pragma int-enums (pop)
#pragma int-enums (push, off)
_Static_assert (sizeof (early_t) == ESIZE, "early_t, made before the flip to off");
#pragma int-enums (pop)
typedef enum {k0, k1}
#pragma int-enums (push, on)
late_on;
#pragma int-enums (pop)
typedef enum {m0, m1}
#pragma int-enums (push, off)
late_off;
#pragma int-enums (pop)
_Static_assert (sizeof (enum fwdon) == ESIZE, "enum fwdon, completed after the pop");
_Static_assert (sizeof (enum fwdoff) == ESIZE, "enum fwdoff, completed after the pop");
_Static_assert (sizeof (late_on) == ESIZE, "late_on, its pragma after the '}'");
_Static_assert (sizeof (late_off) == ESIZE, "late_off, its pragma after the '}'");

static enum sgn flip (enum sgn v)
{
    return v == bad ? yes : bad;
}

static boolean same (activetype p, activetype q)
{
    return p == q ? true : false;
}

/* volatile, so the values go through memory and the calls aren't folded away */
static volatile enum sgn vs;
static volatile struct rec vr;

int main (void)
{
    struct flags f;
    struct rec r;
    unsigned char* p;
    enum sgn s;

    /* signed: -1 reads back as -1, and compares below 0 */
    vs = bad;
    s = vs;
    if (s != -1 || (int) s != -1 || !(s < 0)) return 11;
    vs = yes;
    if ((int) vs != 1) return 12;
    p = (unsigned char*) &vs;
    vs = bad;
    if (p[0] != 0xFF) return 13;
#ifdef INT_ENUMS
    if (p[1] != 0xFF) return 14;
#endif
    /* the default's unsigned byte for boolean, and int under --int-enums: either way true is 1 */
    vr.b = true;
    vr.x = 0x1234;
    vr.a = ac_run;
    r = vr;
    if (r.b != true || (int) r.b != 1 || r.x != 0x1234 || r.a != ac_run) return 15;
    p = (unsigned char*) &r;
    if (p[0] != 1 || p[ESIZE] != 0x34 || p[ESIZE + 1] != 0x12 || p[ESIZE + 2] != ac_run) return 16;
#ifdef INT_ENUMS
    if (p[1] != 0 || p[ESIZE + 3] != 0) return 17;
#endif

    /* bit-fields: each holds its values in its width, the signed one -1 */
    f.s = bad;
    f.on = true;
    f.act = ac_run;
    if (f.s != bad || (int) f.s != -1 || f.on != true || f.act != ac_run) return 18;
    f.s = yes;
    f.act = ac_walk;
    if (f.s != yes || f.on != true || f.act != ac_walk) return 19;

    /* passed to a function and returned from one */
    if (flip (bad) != yes || flip (yes) != bad || (int) flip (yes) != -1) return 20;
    if (same (ac_walk, ac_walk) != true || same (ac_walk, ac_run) != false) return 21;

    /* the enum completed after its pointer was declared */
    laterp = &laterv;
    if (*laterp != l2) return 22;

    return 0;
}
