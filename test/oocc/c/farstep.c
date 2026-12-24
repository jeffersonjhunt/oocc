/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#164: a far pointer stepped in place through another pointer, "++*pp;" or "--p->pos;" as a statement, read
** its high word for the step's value straight after the step, "ldy #$0002 / lda [rN],y", though nothing used it.
** Under -O the dead load goes (src/cc65/codeopt.c, UnusedWrites, FarStepHigh); where the value is used (returned)
** it stays, and so it does where the pointer is volatile: each of its reads is the program's (vstep(), and vback(), a
** volatile struct's member).
** (test/oocc/run.sh, under -O in every model: step() and back() have no "lda [rN],y" after their step's store
** through rN, and used(), vstep() and vback() keep it.)
** The pointers stepped are __far, so that MEDIUM's are stepped the same way as LARGE's. Each is checked by what it
** reaches after the step, through a far pointer into a buffer in bank $0A (RAM in run816, no image's bank in
** either model): a byte at an odd and an even address, a word's low and high bytes, a word at an odd address, and a
** long's low and high words; and by its bank, which a step never changes (spec/abi-65816.md 9.5: steps are on the
** low word, and no object crosses a bank). Each check returns its own number; all pass: 42. expect: 42 */

#define FAR ((unsigned char __far *) 0x0A2000L)     /* bank $0A */

typedef unsigned char __far *bptr;

struct cur {
    int tag;
    bptr pos;
};

void step (bptr __far *pp) { ++*pp; }
void back (struct cur __far *c) { --c->pos; }
bptr used (bptr __far *pp) { return ++*pp; }
void vstep (bptr volatile __far *pp) { ++*pp; }
void vback (struct cur volatile __far *c) { --c->pos; }

static unsigned bank (bptr p) { return (unsigned) ((unsigned long) p >> 16); }
static unsigned word (bptr p) { return p[0] | (p[1] << 8); }
static unsigned long lword (bptr p) { return word (p) | ((unsigned long) word (p + 2) << 16); }

static bptr gp;
static struct cur gc;
static volatile bptr vp;

int main (void)
{
    bptr __far *pp = (bptr __far *) (FAR + 0x100);  /* a far pointer held in bank $0A */
    struct cur __far *fc = (struct cur __far *) (FAR + 0x111);  /* at an odd address */
    unsigned i;

    for (i = 0; i < 16; ++i) {
        FAR[i] = (unsigned char) (0x10 + i);
    }

    gp = FAR;
    step (&gp);                                     /* FAR + 1: odd */
    if (*gp != 0x11 || bank (gp) != 0x0A) return 1;
    step (&gp);                                     /* FAR + 2: even */
    if (*gp != 0x12 || word (gp) != 0x1312) return 2;
    step (&gp);                                     /* FAR + 3: a word at an odd address */
    if (word (gp) != 0x1413 || *(unsigned __far *) gp != 0x1413) return 3;
    step (&gp);                                     /* FAR + 4: a long, both words */
    if (lword (gp) != 0x17161514UL || *(unsigned long __far *) gp != 0x17161514UL) return 4;
    if ((unsigned) (*(unsigned long __far *) gp >> 16) != 0x1716) return 5;

    *pp = FAR + 9;                                  /* the pointer itself in bank $0A */
    step (pp);
    if (*pp != FAR + 10 || **pp != 0x1A || bank (*pp) != 0x0A) return 6;

    gc.tag = 7;
    gc.pos = FAR + 8;
    back (&gc);
    if (gc.pos != FAR + 7 || *gc.pos != 0x17 || gc.tag != 7) return 7;
    back (&gc);                                     /* FAR + 6: even, a long through it */
    if (gc.pos != FAR + 6 || *(unsigned long __far *) gc.pos != 0x19181716UL) return 8;

    fc->tag = 0x5A5A;
    fc->pos = FAR + 6;
    back (fc);
    if (fc->pos != FAR + 5 || *fc->pos != 0x15 || bank (fc->pos) != 0x0A || fc->tag != 0x5A5A) return 9;

    gp = FAR + 14;
    if (used (&gp) != FAR + 15 || gp != FAR + 15 || bank (used (&gp)) != 0x0A) return 10;

    vp = FAR + 2;
    vstep (&vp);
    if (vp != FAR + 3 || *vp != 0x13) return 11;

    fc->pos = FAR + 4;
    vback (fc);
    if (fc->pos != FAR + 3 || *fc->pos != 0x13 || fc->tag != 0x5A5A) return 12;

    return 42;
}
