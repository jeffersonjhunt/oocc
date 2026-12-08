/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(b): data pointers across banks in the large data model (spec/abi-65816.md section 9). Static data is in
** bank 2 (test/oocc/large/large.cfg, DBR set to it), locals in bank 0 (the stack), and a buffer in bank 3 is made
** from a long. Pointers to each are passed, returned, stored (in statics, locals, arrays, structs, through ->),
** compared, subtracted, indexed and stepped, and read back through. Pointers in different banks with equal low
** words must compare unequal. Each check returns its own number; all pass: 42.
** Seen to fail (plans/c4-large-data.md): a pointer's bank dropped on a store through a pointer, == on the low word
** only, a dereference through DBR, an integer made a pointer sign-extended, an index scaled before it is made a
** long, a local's address plus a constant without its carry into the bank (39), and a void initialiser's addresses
** counted as 2 bytes (40). The second review's N1 (41): check 15's pointer stepped by a constant was given sbuf's
** bank, against the compiler before its fix (+1, -1, [-1], +0x8000 and an initialiser). expect: 42 */

#define FAR ((char *) 0x031000L)            /* bank 3: RAM in run816, neither the stack's bank nor the data's */
#define FARNODE ((struct node *) 0x031100L) /* a struct there */

struct node {
    char *name;
    int value;
    struct node *next;
};

static char sbuf[16] = "static";            /* bank 2 */
static int stab[8] = { 10, 11, 12, 13, 14, 15, 16, 17 };
static char *ptrs[3];                       /* BSS, bank 2 */
static struct node snode;
static int *sp;
static char *sinit = (char *) ((long) sbuf + 2);   /* static initialisers: 24-bit addresses */
static long linit = (long) stab;
static char *finit = FAR + 1;
static char *strs[] = { "lit", sbuf + 1 };
static void vinit = { (char) 1, sbuf, FAR, 0x1234 };   /* cc65's void initialiser: addresses of 4 bytes */
static int vafter = 77;
#define NEXT(x) ((char *) ((long) (x) + 0x10000L))  /* check 15's pointer: bank 3, x's low word */
static char *ninit = NEXT(sbuf) + 1;        /* the second review's N1: an initialiser stepped from it */
static volatile int one = 1;

static int bank(const void *p) { return (int) ((unsigned long) p >> 16); }
static unsigned low(const void *p) { return (unsigned) (unsigned long) p; }

/* the first argument in A and X, the second in a 4-byte slot */
static char at(const char *p, int i) { return p[i]; }
static int sum2(const int *a, const int *b) { return *a + *b; }
static char *pass(char *p) { return p; }
static char *pick(int which, char *a, char *b) { return which ? b : a; }
static void put(char **where, char *what) { *where = what; }
static void bump(int *p) { *p += 5; }
static int same(const void *a, const void *b) { return a == b; }

static int checks(void)
{
    char lbuf[8];                           /* bank 0 */
    int lv = 7;
    char *lptrs[3];
    struct node lnode;
    struct node *np;
    char *p;
    char *q;
    int i;

    lbuf[0] = 'l'; lbuf[1] = 'o'; lbuf[2] = 0;
    for (i = 0; i < 16; ++i) {
        FAR[i] = (char) ('A' + i);
    }

    /* where each is */
    if (sizeof (char *) != 4 || sizeof (struct node) != 10) return 1;
    if (bank (sbuf) != 2 || bank (&lv) != 0 || bank (lbuf) != 0 || bank (FAR) != 3) return 2;

    /* passed and read through, each bank */
    if (at (sbuf, 1) != 't' || at (lbuf, 1) != 'o' || at (FAR, 2) != 'C') return 3;
    if (sum2 (&lv, &stab[2]) != 19 || sum2 (&stab[1], &lv) != 18) return 4;
    if (pass (FAR) != FAR || *pass (lbuf) != 'l' || *pass (sbuf + 2) != 'a') return 5;
    if (*pick (1, sbuf, FAR + 3) != 'D' || *pick (0, lbuf, FAR) != 'l') return 6;

    /* stored: in statics, locals, arrays, structs, and through pointers */
    ptrs[0] = lbuf; ptrs[1] = sbuf; ptrs[2] = FAR + 4;
    lptrs[0] = FAR + 5; lptrs[1] = lbuf + 1; lptrs[2] = sbuf + 3;
    if (*ptrs[0] != 'l' || *ptrs[1] != 's' || *ptrs[2] != 'E') return 7;
    if (*lptrs[0] != 'F' || *lptrs[1] != 'o' || *lptrs[2] != 't') return 8;
    put (&ptrs[0], FAR + 6);
    put (&lptrs[1], sbuf);
    put (&p, lbuf + 2);
    if (*ptrs[0] != 'G' || *lptrs[1] != 's' || p != lbuf + 2 || bank (ptrs[0]) != 3) return 9;
    sp = &lv;
    *sp = 9;
    if (lv != 9 || sp != &lv) return 10;

    /* structs, and -> through a pointer in each bank */
    snode.name = FAR + 7; snode.value = 1; snode.next = &lnode;
    lnode.name = sbuf; lnode.value = 2; lnode.next = FARNODE;
    np = FARNODE;
    np->name = lbuf; np->value = 3; np->next = &snode;
    if (*snode.next->name != 's' || snode.next->next->value != 3) return 11;
    if (*snode.next->next->name != 'l' || snode.next->next->next != &snode) return 12;
    if (*np->next->name != 'H' || np->next->next->next == np->next) return 13;
    np = &snode;
    for (i = 0; i < 4; ++i) {
        np = np->next;                      /* snode, lnode, far, snode, lnode */
    }
    if (np != &lnode || np->value != 2) return 14;

    /* equal low words in different banks: unequal */
    p = (char *) ((long) sbuf + 0x10000L);  /* bank 3, sbuf's low word */
    if (bank (p) != 3 || low (p) != low (sbuf)) return 15;
    if (p == sbuf || !(p != sbuf) || same (p, sbuf)) return 16;
    /* the second review's N1: the same pointer stepped by a constant, folded, against the step made at run time.
       These stay in sbuf's next bank only because the link puts sbuf below $8000: a folded step that left the
       bank would carry, where the run-time step wraps (spec 9.5, the third review's G1) */
    if (NEXT(sbuf) + 1 != p + one || NEXT(sbuf) - 1 != p - one || &NEXT(sbuf)[-1] != &p[-one]) return 41;
    if (NEXT(sbuf) + 0x8000 != p + 0x8000 * one || ninit != p + one || bank (ninit) != 3) return 41;
    q = (char *) ((long) lbuf + 0x20000L);  /* bank 2, lbuf's low word */
    if (q == lbuf || same (lbuf, q) || !same (lbuf, lbuf + 0)) return 17;
    {
        /* a local's address made a long, plus a constant under 64K: the carry reaches the bank */
        unsigned long a = (unsigned long) lbuf;
        unsigned long b = (unsigned long) lbuf + 0x8000UL;
        unsigned long c = (unsigned long) ((long) lbuf + 0xFFFFL);
        unsigned long d = (unsigned long) &lv + 0xC000UL;
        if (b != a + 0x8000UL || c != a + 0xFFFFUL || (b >> 16) != 1) return 39;
        if (d - (unsigned long) &lv != 0xC000UL || (d >> 16) != 1) return 39;
    }
    q = (char *) 0x010000L;                 /* bank 1, offset 0: not null */
    if (q == 0 || !q) return 18;

    /* within one object: order, difference, index, steps */
    p = FAR + 10;
    q = FAR + 3;
    if (!(q < p) || p <= q || p - q != 7 || q - p != -7) return 19;
    if (p[-1] != 'J' || q[2] != 'F' || *(p - 4) != 'G' || (p - 4)[1] != 'H') return 20;
    i = -3;
    if (p[i] != 'H' || *(p + i) != 'H' || i[p] != 'H') return 21;
    if (*p++ != 'K' || *p != 'L' || *--p != 'K' || *(p += 2) != 'M' || *(p -= 3) != 'J') return 22;
    if (&stab[5] - &stab[1] != 4 || stab + 7 - stab != 7) return 23;
    {
        int *ip = &stab[6];
        long l = -2;
        unsigned char uc = 1;
        signed char sc = -1;
        if (ip[l] != 14 || ip[uc] != 17 || ip[sc] != 15 || *(ip - 3) != 13) return 24;
        ip -= 4;
        if (*ip != 12 || bank (ip) != 2) return 25;
    }

    /* through a pointer to a pointer, and a value stepped in place in each bank */
    {
        char **pp = &ptrs[2];               /* bank 2, holding a bank 3 pointer */
        (*pp)++;
        if (**pp != 'F' || bank (*pp) != 3) return 26;
        *pp += 3;
        if (**pp != 'I') return 27;
        pp = lptrs;                         /* bank 0, holding a bank 3 pointer */
        ++*pp;
        if (**pp != 'G' || bank (*pp) != 3) return 28;
    }
    lv = 1;
    bump (&lv);
    bump (&stab[0]);
    bump ((int *) (FAR + 14));
    if (lv != 6 || stab[0] != 15 || *(int *) (FAR + 14) != 0x504F + 5) return 29;

    /* conversions (9.5): from 16 bits, zero-extended; from a long, byte 3 cleared */
    i = -1;
    p = (char *) i;
    if ((unsigned long) p != 0xFFFFUL || (unsigned long) (char *) -1 != 0xFFFFUL) return 30;
    {
        long l = 0x7F031000L;
        p = (char *) l;
        if (p != FAR || (unsigned long) (char *) 0x7F031000L != 0x031000UL || *p != 'A') return 31;
    }

    /* a long way through a big object in bank 3 (60,000 bytes): the index is made a long before it is scaled,
    ** as 20000 shorts scaled in 16 bits is negative, and widened after that it would carry into bank 4 */
    {
        short *base = (short *) 0x030010L;
        short *s = base + 30000;
        int n = 20000;
        if (s - n != base + 10000 || &s[-n] != base + 10000 || (unsigned long) (s - n) != 0x034E30UL) return 32;
        s -= n;
        if (s != base + 10000) return 33;
        s += n;
        if (s != base + 30000 || s - base != 30000) return 34;
        {
            short *held[2];
            short **hp = &held[1];          /* stepped through a pointer: the compound assignment's own path */
            held[1] = s;
            *hp -= n;
            if (held[1] != base + 10000) return 35;
            *hp += n;
            if (held[1] != base + 30000 || *hp - base != 30000) return 36;
        }
    }

    /* static initialisers */
    if (*sinit != 'a' || (int *) linit != stab || bank (sinit) != 2 || (linit >> 16) != 2) return 37;
    if (*finit != 'B' || bank (finit) != 3 || *strs[0] != 'l' || *strs[1] != 't' || bank (strs[0]) != 2) return 38;
    {
        unsigned char *v = (unsigned char *) &vinit;
        if (sizeof vinit != 11 || v[0] != 1 || *(char **) (v + 1) != sbuf || *(char **) (v + 5) != FAR) return 40;
        if (*(int *) (v + 9) != 0x1234 || vafter != 77) return 40;
    }
    return 0;
}

int main(void)
{
    int r = checks ();
    return r ? r : 42;
}
