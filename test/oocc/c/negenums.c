/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#180: a negative enum constant followed by implied ones. Upstream cc65 added one to the previous value in 32
** bits, unsigned, and on a host whose long is 64 bits read the sum back as a large positive number: -2 then became
** 4294967295, and the compiler stopped ("Unexpected failure with GetEnumeratorType"). Only -1, which wraps to 0,
** worked. test/oocc/run.sh runs this file as every c/ test, and again compiled with --int-enums -DINT_ENUMS, where
** every enum type here but wide is int. The types and values are checked at compile time; each check at run time
** that fails returns its own number. expect: 0 */

enum small {a = -2, b, c};
#pragma warn (int-enums, push, off)
enum wide {l0 = -40000L, l1};
#pragma warn (int-enums, pop)
enum mixed {m0 = -300, m1, m2 = -32767 - 1, m3, m4};
enum err {E_X = -3, E_Y, E_Z, E_OK};

#ifdef INT_ENUMS
#define ESIZE 2
#else
#define ESIZE 1
#endif

/* the types, at compile time */
_Static_assert (sizeof (enum small) == ESIZE, "enum small: -2..0, a signed char by default");
_Static_assert (sizeof (enum wide) == 4, "enum wide: a long either way");
_Static_assert (sizeof (enum mixed) == 2, "enum mixed: an int either way");
_Static_assert (sizeof (enum err) == ESIZE, "enum err: -3..0");
_Static_assert (sizeof (l1) == sizeof (long), "l1 is a long constant");
_Static_assert (sizeof (b) == sizeof (int), "b is an int constant");
/* the constants' values */
_Static_assert (a == -2 && b == -1 && c == 0, "a, b, c");
_Static_assert (l0 == -40000L && l1 == -39999L, "l0, l1");
_Static_assert (m1 == -299 && m3 == -32767 && m4 == -32766, "m1, m3, m4");
_Static_assert (E_Y == -2 && E_Z == -1 && E_OK == 0, "E_Y, E_Z, E_OK");

/* volatile, so the values go through memory */
static volatile enum small vs;
static volatile enum wide vw;
static volatile enum err ve;

int main (void)
{
    vs = b;
    if (vs != -1 || (int) vs != -1 || !(vs < 0)) return 5;
    vs = a;
    if ((int) vs != -2) return 6;
    vw = l1;
    if (vw != -39999L || (long) vw != -39999L) return 7;
    ve = E_Z;
    if (ve != E_Z || (int) ve != -1) return 8;
    return 0;
}
