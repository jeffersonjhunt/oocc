/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#148: in LARGE a long read through a far pointer whose high word is dropped ("p->l & $FF") read the high
** word into A, "ldy #$0002 / lda [r0],y", then replaced it by the low word's load straight after. Under -O the dead
** load goes (src/cc65/codeopt.c, UnusedWrites), at offset 0 and at another; where the high word is used (the whole
** long returned, tested against 0, or its high word alone) it stays, and so it does where the long is volatile:
** each of its reads is the program's (vlow()).
** (test/oocc/run.sh: under -O in LARGE, low() and lowat() have no "lda [rN],y" straight before another load
** through rN, and vlow() keeps its "lda [rN],y" straight before "lda [rN]".)
** Each check returns its own number; all pass: 42. expect: 42 */

struct first { unsigned long code; int x; };
struct second { int x; unsigned long code; };

unsigned long low (const struct first *p) { return p->code & 0x00FFUL; }
unsigned long lowat (const struct second *p) { return p->code & 0x0FF0UL; }
long whole (const long *p) { return *p; }
int nonzero (const long *p) { return *p != 0; }
unsigned high (const unsigned long *p) { return (unsigned) (*p >> 16); }
unsigned long vlow (volatile unsigned long *p) { return *p & 0x00FFUL; }

static struct first f = { 0x12345678UL, 7 };
static struct second s = { 9, 0x9ABCDEF0UL };
static long a = 0x00010000L;
static long b = 0;
static unsigned long h = 0xBEEF0001UL;
static volatile unsigned long v = 0x12345678UL;

int main (void)
{
    if (low (&f) != 0x78UL) return 1;
    if (lowat (&s) != 0x0EF0UL) return 2;
    if (whole (&a) != 0x00010000L) return 3;
    if (nonzero (&a) != 1) return 4;
    if (nonzero (&b) != 0) return 5;
    if (high (&h) != 0xBEEFu) return 6;
    if (vlow (&v) != 0x78UL) return 7;
    return 42;
}
