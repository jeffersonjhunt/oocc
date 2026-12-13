/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: the __far qualifier (spec/abi-65816.md 9.10), as test/oocc/large/farptr.c is for LARGE's pointers. A
** buffer in bank $0A (RAM in run816, no image's bank in either model) is reached by far pointers made from longs;
** they are read and written through, passed and returned (in A and X, and in a stack slot), stored in statics,
** locals, arrays and struct members, compared, subtracted, indexed and stepped, and converted to and from near
** pointers and integers. __far is written before and after the type, with const and volatile in either order, and
** as __far__. In MEDIUM a near pointer made far has bank 0 and a null one stays null; in LARGE, where every pointer
** is far, __far changes nothing and the same checks hold but for the banks. Each check returns its own number;
** all pass: 42. expect: 42 */

#define FAR ((char __far *) 0x0A1000L)          /* bank $0A */
#define FARNODE ((struct node __far *) 0x0A1100L)

struct node {
    char __far *name;
    int value;
    struct node __far *next;
};

struct pair {
    int a;
    int b;
    char c[5];
};

struct small {
    char x;
    char y;
};

struct bits {
    unsigned lo : 3;
    unsigned mid : 6;
    unsigned hi : 7;
};

static char sbuf[8] = "static";
static char __far *fptrs[3];
static char __far *finit = (char __far *) 0x0A1000L + 1;
static char __far *sinit = sbuf + 2;
static char __far *fstrs[] = { "lit", sbuf + 1 };
static struct node snode;
static volatile int one = 1;
static const char __far *cf1;
static __far const char *cf2;
static char const __far *cf3;
static __far__ char *ff;

static unsigned bank (const void __far *p) { return (unsigned) ((unsigned long) p >> 16); }

/* the first argument in A and X, the second in a 4-byte slot */
static char at (const char __far *p, int i) { return p[i]; }
static char at2 (int i, const char __far *p) { return p[i]; }
static char __far *pass (char __far *p) { return p; }
static char __far *pick (int which, char __far *a, char __far *b) { return which ? b : a; }
static void put (char __far **where, char __far *what) { *where = what; }
static void putf (char __far * __far *where, char __far *what) { *where = what; }
static void bump (int __far *p) { *p += 5; }
static int same (const void __far *a, const void __far *b) { return a == b; }
static char nearat (const char *p, int i) { return p[i]; }
static int sum (struct pair s) { return s.a + s.b + s.c[4]; }
static int sumsmall (struct small s) { return s.x + s.y; }
static struct pair fetch (const struct pair __far *p) { return *p; }

static int checks (void)
{
    char lbuf[8];
    char __far *lptrs[3];
    struct node lnode;
    struct node __far *np;
    struct pair lp;
    struct pair __far *pp = (struct pair __far *) 0x0A1200L;
    char __far *p;
    char __far *q;
    char *n;
    int i;

    lbuf[0] = 'l'; lbuf[1] = 'o'; lbuf[2] = 0;
    for (i = 0; i < 16; ++i) {
        FAR[i] = (char) ('A' + i);
    }

    /* sizes and banks */
    if (sizeof (char __far *) != 4 || sizeof (struct node) != 10 || sizeof (char __far * __far *) != 4) return 1;
#ifndef __OOCC_LARGE__
    if (sizeof (char *) != 2 || sizeof (char * __far *) != 4 || sizeof (char __far **) != 2) return 1;
    if (bank (sbuf) != 0 || bank (lbuf) != 0) return 2;
#endif
    if (bank (FAR) != 0x0A) return 2;

    /* read and written through, passed and returned */
    if (*FAR != 'A' || FAR[3] != 'D' || at (FAR, 2) != 'C' || at2 (4, FAR) != 'E') return 3;
    if (at (sbuf, 1) != 't' || at (lbuf, 1) != 'o' || at2 (0, lbuf) != 'l') return 4;
    if (pass (FAR) != FAR || *pass (lbuf) != 'l' || *pass (sbuf + 2) != 'a') return 5;
    if (*pick (1, sbuf, FAR + 3) != 'D' || *pick (0, lbuf, FAR) != 'l') return 6;
    p = FAR + 6;
    *p = 'g';
    p[1] = 'h';
    if (FAR[6] != 'g' || FAR[7] != 'h') return 7;
    FAR[6] = 'G';
    FAR[7] = 'H';

    /* stored: in statics, locals, arrays, structs, and through pointers, near and far */
    fptrs[0] = lbuf; fptrs[1] = sbuf; fptrs[2] = FAR + 4;
    lptrs[0] = FAR + 5; lptrs[1] = lbuf + 1; lptrs[2] = sbuf + 3;
    if (*fptrs[0] != 'l' || *fptrs[1] != 's' || *fptrs[2] != 'E') return 8;
    if (*lptrs[0] != 'F' || *lptrs[1] != 'o' || *lptrs[2] != 't') return 8;
    put (&fptrs[0], FAR + 6);
    put (&lptrs[1], sbuf);
    put (&p, lbuf + 2);
    if (*fptrs[0] != 'G' || *lptrs[1] != 's' || p != lbuf + 2 || bank (fptrs[0]) != 0x0A) return 9;
    putf ((char __far * __far *) (FAR + 0x40), FAR + 9);
    if (**(char __far * __far *) (FAR + 0x40) != 'J') return 9;

    /* structs: far pointers as members, and -> through a far pointer */
    snode.name = FAR + 7; snode.value = 1; snode.next = &lnode;
    lnode.name = sbuf; lnode.value = 2; lnode.next = FARNODE;
    np = FARNODE;
    np->name = lbuf; np->value = 3; np->next = &snode;
    if (*snode.next->name != 's' || snode.next->next->value != 3) return 10;
    if (*snode.next->next->name != 'l' || snode.next->next->next != &snode) return 11;
    if (*np->next->name != 'H' || np->next->next->next == np->next) return 12;
    np->value += 10;
    ++np->value;
    if (FARNODE->value != 14 || np->value-- != 14 || FARNODE->value != 13) return 13;
    np = &snode;
    for (i = 0; i < 4; ++i) {
        np = np->next;                      /* snode, lnode, far, snode, lnode */
    }
    if (np != &lnode || np->value != 2) return 14;
    /* a struct copied to and from far memory, by value and through a far pointer */
    lp.a = 1; lp.b = 2; lp.c[0] = 'x'; lp.c[4] = 'y';
    *pp = lp;
    pp->b = 20;
    lp = *pp;
    if (lp.a != 1 || lp.b != 20 || lp.c[4] != 'y' || pp->c[0] != 'x' || bank (&pp->c[1]) != 0x0A) return 15;

    /* equal low words in different banks: unequal; near against far, the near one made far */
    p = (char __far *) ((long) FAR + 0x10000L);
    if (bank (p) != 0x0B || (unsigned) (unsigned long) p != 0x1000) return 16;
    if (p == FAR || !(p != FAR) || same (p, FAR)) return 16;
    n = sbuf;
    p = sbuf;
    if (p != n || !(n == p) || !same (n, p)) return 17;
#ifndef __OOCC_LARGE__
    if (bank (p) != 0 || p == (char __far *) ((long) n + 0x0A0000L)) return 17;
#endif
    q = (char __far *) 0x0A0000L;           /* offset 0 of a bank: not null */
    if (q == 0 || !q) return 18;

    /* within one object: order, difference, index, steps */
    p = FAR + 10;
    q = FAR + 3;
    if (!(q < p) || p <= q || p - q != 7 || q - p != -7) return 19;
    if (p[-1] != 'J' || q[2] != 'F' || *(p - 4) != 'G' || (p - 4)[1] != 'H') return 20;
    i = -3;
    if (p[i] != 'H' || *(p + i) != 'H' || i[p] != 'H') return 21;
    if (*p++ != 'K' || *p != 'L' || *--p != 'K' || *(p += 2) != 'M' || *(p -= 3) != 'J') return 22;
    {
        int __far *ip = (int __far *) (FAR + 0x20);
        long l = -2;
        unsigned char uc = 1;
        signed char sc = -1;
        for (i = 0; i < 8; ++i) {
            ip[i] = 10 + i;
        }
        ip += 6;
        if (ip[l] != 14 || ip[uc] != 17 || ip[sc] != 15 || *(ip - 3) != 13) return 23;
        ip -= 4;
        if (*ip != 12 || bank (ip) != 0x0A) return 23;
        bump (ip);
        if (*ip != 17) return 23;
    }

    /* the bank boundary (9.5): a constant subscript carries into the next bank, a variable one wraps in its own */
    *(char __far *) 0x0B0010L = 'n';
    *(char __far *) 0x0A0010L = 'w';
    p = (char __far *) 0x0AFFF0L;
    i = 0x20;
    if (p[0x20] != 'n' || p[i] != 'w' || *(p + i) != 'w') return 24;

    /* a long way through a big object in bank $0A (60,000 bytes): the index is made a long before it is scaled */
    {
        short __far *base = (short __far *) 0x0A0010L;
        short __far *s = base + 30000;
        int k = 20000;
        if (s - k != base + 10000 || &s[-k] != base + 10000 || (unsigned long) (s - k) != 0x0A4E30UL) return 25;
        s -= k;
        if (s != base + 10000) return 26;
        s += k;
        if (s != base + 30000 || s - base != 30000) return 27;
    }

    /* conversions: near to far (bank 0 in MEDIUM, null stays null), far to near (the low word), integers */
    n = 0;
    p = n;
    if (p != 0 || (unsigned long) p != 0) return 28;
    n = (char *) (FAR + 1);                 /* cast: the bank is lost */
#ifndef __OOCC_LARGE__
    if ((unsigned) n != 0x1001) return 29;
#endif
#ifdef __OOCC_LARGE__
    if (nearat (n, 1) != 'C') return 29;
#else
    if (nearat (sbuf, 1) != 't') return 29;
#endif
    i = -1;
    p = (char __far *) i;
    if ((unsigned long) p != 0xFFFFUL || (unsigned long) (char __far *) -1 != 0xFFFFUL) return 30;
    {
        long l = 0x7F0A1000L;
        p = (char __far *) l;
        if (p != FAR || (unsigned long) (char __far *) 0x7F0A1000L != 0x0A1000UL || *p != 'A') return 31;
    }

    /* static initialisers */
    if (*finit != 'B' || bank (finit) != 0x0A || *sinit != 'a' || *fstrs[0] != 'l' || *fstrs[1] != 't') return 32;

    /* const and volatile, in either order, and __far__ */
    cf1 = FAR; cf2 = FAR + 1; cf3 = FAR + 2; ff = FAR + 3;
    if (*cf1 != 'A' || *cf2 != 'B' || *cf3 != 'C' || *ff != 'D') return 33;
    {
        volatile int __far *v1 = (volatile int __far *) (FAR + 0x30);
        __far volatile int *v2 = (__far volatile int *) (FAR + 0x30);
        int volatile __far *v3 = (int volatile __far *) (FAR + 0x30);
        char __far * const cp = FAR + 4;
        *v1 = 0x1234;
        if (*v2 != 0x1234 || *v3 != 0x1234 || *cp != 'E' || sizeof v2 != 4) return 34;
    }

    /* a "?:" of a near pointer and a far one: far */
    p = one ? sbuf : FAR;
    q = one ? FAR : lbuf;
    if (*p != 's' || q != FAR || *(one ? lbuf : FAR + one) != 'l' || *(!one ? lbuf : FAR + one) != 'B') return 35;
    p = one ? FAR : 0;
    if (p != FAR || (!one ? FAR : 0) != 0) return 35;

    /* structs from far memory by value, as an argument and a result; a far pointer stepped where a far pointer
    ** points; bit-fields through a far pointer */
    {
        struct pair __far *fp = (struct pair __far *) 0x0A1300L;
        struct small __far *sp = (struct small __far *) 0x0A1320L;
        struct pair r;
        fp->a = 100; fp->b = 20; fp->c[4] = 3;
        sp->x = 4; sp->y = 5;
        r = fetch (fp);
        if (sum (*fp) != 123 || sumsmall (*sp) != 9 || r.b != 20 || fetch (fp).c[4] != 3) return 36;
    }
    {
        char __far * __far *fpp = (char __far * __far *) (FAR + 0x50);
        *fpp = FAR + 1;
        (*fpp)++;
        ++*fpp;
        *fpp += 2;
        if (**fpp != 'F' || (*fpp)[-1] != 'E' || *fpp != FAR + 5) return 37;
    }
    {
        struct bits __far *bp = (struct bits __far *) 0x0A1340L;
        bp->lo = 5; bp->mid = 33; bp->hi = 100;
        bp->mid++;
        bp->hi -= 1;
        if (bp->lo != 5 || bp->mid != 34 || bp->hi != 99) return 38;
    }
    return 0;
}

int main (void)
{
    int r = checks ();
    return r ? r : 42;
}
