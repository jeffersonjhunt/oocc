/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#152: two loads of a long's half the code then dropped. In MEDIUM, "*p & 0xFF" read the high word into X,
** "ldx a:$0002,y", straight before the low word's "lda a:$0000,y", and X was then replaced ("ldx #$0000"). Through
** a far pointer, "(unsigned) (*p >> 16)" read the high word, moved it to X, then read the low word into A,
** "lda [r0],y / tax / lda [r0]", and A was then replaced ("txa"). Under -O both dead loads go (src/cc65/codeopt.c,
** UnusedWrites); where the long is volatile they stay, each of its reads the program's.
** oocc#156: in MEDIUM, "(unsigned) (*p >> 16)" through a near pointer read the high word into X, "ldx a:$0002,y",
** then the low word into A, "lda a:$0000,y", and A was then replaced ("txa"). Under -O the "lda" goes too; where
** the long is volatile it stays. (In LARGE every pointer is far: mhigh() is fhigh()'s case there.)
** (test/oocc/run.sh, under -O in every model: mlow(), fhigh() and mhigh() read their long through the pointer once,
** vmlow(), vfhigh() and vmhigh(), the same of a volatile long, twice.)
** Each check returns its own number; all pass: 42. expect: 42 */

struct rec { int x; unsigned long code; };

unsigned long mlow (const unsigned long *p) { return *p & 0x00FFUL; }
unsigned fhigh (const unsigned long __far *p) { return (unsigned) (*p >> 16); }
unsigned long vmlow (volatile unsigned long *p) { return *p & 0x00FFUL; }
unsigned vfhigh (volatile unsigned long __far *p) { return (unsigned) (*p >> 16); }
unsigned long mlowat (const struct rec *p) { return p->code & 0x0FF0UL; }
unsigned fhighat (const struct rec __far *p) { return (unsigned) (p->code >> 16); }
unsigned mhigh (const unsigned long *p) { return (unsigned) (*p >> 16); }
unsigned vmhigh (volatile unsigned long *p) { return (unsigned) (*p >> 16); }

static unsigned long a = 0x12345678UL;
static volatile unsigned long v = 0x9ABCDEF0UL;
static struct rec r = { 7, 0xBEEF1234UL };

int main (void)
{
    if (mlow (&a) != 0x78UL) return 1;
    if (fhigh (&a) != 0x1234u) return 2;
    if (vmlow (&v) != 0xF0UL) return 3;
    if (vfhigh (&v) != 0x9ABCu) return 4;
    if (mlowat (&r) != 0x0230UL) return 5;
    if (fhighat (&r) != 0xBEEFu) return 6;
    if (mhigh (&a) != 0x1234u) return 7;
    if (vmhigh (&v) != 0x9ABCu) return 8;
    return 42;
}
