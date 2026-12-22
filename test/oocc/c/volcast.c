/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#151: a volatile object read through a narrowing cast was read only in part: "(int)*p" on a volatile long
** loaded its low word alone, with or without -O, as the cast narrowed the lvalue before its load (typeconv.c,
** DoConversion). C counts the read as an access to the whole object, and a device register may latch or clear when
** its high word is read. Now it is read whole, then narrowed.
** (test/oocc/run.sh, in every model, plain and -O: wint() and wchar() read the long through its pointer twice,
** its high word and its low, and ichar() the int once, a 16-bit load of both its bytes.)
** Each check returns its own number; all pass: 42. expect: 42 */

volatile long *lp;
volatile int *ip;

int wint (void) { return (int) *lp; }
int wchar (void) { return (char) *lp; }
int ichar (void) { return (char) *ip; }

static long lcell = 0x12345678L;
static int icell = 0x1234;

int main (void)
{
    lp = &lcell;
    ip = &icell;
    if (wint () != 0x5678) return 1;
    if (wchar () != 0x78) return 2;
    if (ichar () != 0x34) return 3;
    lcell = -2L;
    if (wint () != -2) return 4;
    if (wchar () != (char) -2) return 5;
    return 42;
}
