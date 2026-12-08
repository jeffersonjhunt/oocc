/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(e): a data pointer's steps on its low word in the large data model (plans/c4e-large-speed.md, spec 9.5:
** p++, p += n, p + i and p - i change the low word and keep the bank, the same result for every case C defines,
** as no object crosses a bank or includes a bank's last byte, 9.3). Objects in bank 3 (one ending at the bank's
** second-last byte, $03FFFE, so one past its end is $03FFFF), in bank 2 (static data: test/oocc/large/large.cfg)
** and in bank 0 (locals) are walked from end to end and back by pointers held in locals, statics, struct members
** and through pointers, each kind of step, the value used and not, by int, unsigned, char, signed char and long
** amounts; each pointer is compared with the end, its bank and the elements it reads checked, and p - q is the
** exact difference. Each check returns its own number; all pass: 42.
** Seen to fail, plain and -O, against compilers broken in a scratch copy (plans/c4e-large-speed.md, progress):
** p + i leaving X as the index's, not the pointer's bank (8), a stepped pointer variable's value given bank 0 (6),
** a local array's element address leaving X as it was (24), and a step through a pointer to it, its value used,
** leaving X as it was (19). expect: 42 */

#define EDGE ((unsigned char *) 0x03FF02L)  /* 253 bytes to $03FFFE: one past the end is $03FFFF */
#define EDGEN 253
#define FARI ((int *) 0x031000L)            /* 100 ints in bank 3 */

struct cursor {
    int pad;
    unsigned char *p;
    long *lp;
};

static long stab[20];
static unsigned char *sp;
static struct cursor scur;

static int bank(const void *p) { return (int) ((unsigned long) p >> 16); }
static unsigned low(const void *p) { return (unsigned) (unsigned long) p; }

/* steps through a pointer to a pointer: n816_addeqind's form */
static void stepn(unsigned char **pp, int n) { while (n--) (*pp)++; }
static unsigned char *bump(unsigned char **pp) { return ++*pp; }
static unsigned char *back(unsigned char **pp) { return (*pp)--; }
static void stepc(struct cursor *c) { c->p++; c->lp += 2; }

static unsigned sumc(const unsigned char *p, const unsigned char *end)
{
    unsigned s = 0;
    while (p < end) s += *p++;
    return s;
}

static int checks(void)
{
    unsigned char *p, *q, *end = EDGE + EDGEN;
    int *ip, *iend;
    long *lp;
    long lbuf[12];
    int i, n;
    unsigned u;
    char c;
    signed char sc;
    long l;
    unsigned s;

    for (i = 0; i < EDGEN; ++i) EDGE[i] = (unsigned char) (i + 1);
    for (i = 0; i < 100; ++i) FARI[i] = i * 3;
    for (i = 0; i < 20; ++i) stab[i] = 0x10000L * i - i;
    for (i = 0; i < 12; ++i) lbuf[i] = -i;

    /* one past the end is $03FFFF, still bank 3 */
    if (bank (end) != 3 || low (end) != 0xFFFF || end - EDGE != EDGEN) return 1;

    /* a local walked with p++ to one past the end, compared with it each step */
    s = 0;
    for (p = EDGE; p != end; p++) s += *p;
    if (s != 32131U || p != end || bank (p) != 3 || low (p) != 0xFFFF) return 2;
    if (sumc (EDGE, end) != 32131U) return 3;
    /* and back with --p, and with the value used */
    for (n = 0; p > EDGE; ++n) --p;
    if (n != EDGEN || p != EDGE || bank (p) != 3) return 4;
    p = end;
    q = p--;
    if (q != end || *p != EDGEN || bank (q) != 3 || bank (p) != 3) return 5;
    q = ++p;
    if (q != end || p != end) return 6;

    /* p + i and p - i, each kind of i, to the end and back */
    p = EDGE;
    i = EDGEN; u = 100; c = 7; sc = -3; l = 250L;
    if (p + i != end || (p + i) - p != EDGEN || bank (p + i) != 3 || low (p + i) != 0xFFFF) return 7;
    if (p[u] != 101 || p[c] != 8 || (p + u)[sc] != 98 || p[l] != 251 || *(p + l + 2) != 253) return 8;
    q = end - i;
    if (q != EDGE || bank (q) != 3 || *(end - u) != 154 || (end - l)[sc] != 1 || end[-1] != EDGEN) return 9;
    q = p + i - 1;
    if (*q != EDGEN || q - p != EDGEN - 1 || !(q < end) || q >= end) return 10;

    /* p += n and p -= n, by constants and variables, the value used */
    p = EDGE;
    p += 3;
    p += u;
    if (*p != 104 || bank (p) != 3) return 11;
    q = (p += 150);
    if (q != end || p != end || bank (q) != 3) return 12;
    p -= i;
    if (p != EDGE) return 13;
    p += l;
    p -= sc;
    if (p[-1] != EDGEN || p - EDGE != 253 || p != end) return 14;

    /* ints: steps of 2 bytes, a long index, a negative one */
    ip = FARI;
    iend = FARI + 100;
    for (n = 0; ip < iend; ip += 4) n += *ip;
    if (n != 3600 || ip != iend || bank (ip) != 3 || ip - FARI != 100) return 15;
    ip = FARI + 50;
    if (ip[sc] != 141 || ip[l - 210] != 270 || *(ip - c) != 129 || (ip + (u - 51))[0] != 297) return 16;

    /* through a pointer to the pointer, and a struct's member */
    p = EDGE;
    stepn (&p, EDGEN);
    if (p != end || bank (p) != 3) return 17;
    q = back (&p);
    if (q != end || *p != EDGEN || bank (p) != 3) return 18;
    q = bump (&p);
    if (q != end || p != end) return 19;
    scur.p = EDGE + 10;
    scur.lp = stab;
    stepc (&scur);
    stepc (&scur);
    if (*scur.p != 13 || bank (scur.p) != 3 || *scur.lp != 0x40000L - 4 || bank (scur.lp) != 2) return 20;
    scur.p += 241;
    scur.lp += u - 96;
    if (scur.p != end || scur.lp != &stab[8] || *scur.lp != 0x80000L - 8) return 21;

    /* a static pointer stepped, to bank 2's static data and bank 3 */
    sp = EDGE;
    while (sp < end) ++sp;
    if (sp != end || bank (sp) != 3) return 22;
    sp -= 2;
    if (*sp-- != EDGEN - 1 || *sp != EDGEN - 2) return 23;

    /* a local array: element addresses by p + i, in bank 0 */
    lp = lbuf;
    if (bank (lbuf + (i - 250)) != 0 || lbuf[u - 95] != -5 || *(lbuf + c) != -7 || (lbuf + 11)[sc] != -8) return 24;
    for (n = 0, lp = lbuf; lp < lbuf + 12; lp++) n += (int) *lp;
    if (n != -66 || lp - lbuf != 12 || bank (lp) != 0) return 25;
    lp = &lbuf[i - 245];
    lp -= 4;
    if (*lp != -4 || bank (lp) != 0) return 26;

    /* the static array by a pointer */
    lp = stab + 19;
    lp -= u - 90;
    if (*lp != 0x90000L - 9 || bank (lp) != 2 || lp - stab != 9) return 27;

    return 42;
}

int main(void)
{
    return checks();
}
