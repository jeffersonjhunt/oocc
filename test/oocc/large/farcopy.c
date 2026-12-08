/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C4(b): structs copied between banks in the large data model (spec/abi-65816.md section 9): static data in
** bank 2 (large.cfg), locals in bank 0, a buffer in bank 3 made from a long. A struct of 12 bytes (copied by
** n816_copy, through two 24-bit pointers) and one of 4 (through A and X) are assigned between every pair of banks,
** directly and through pointers, and a local struct and pointer array are initialised from static data (copied
** into bank 0). Each check returns its own number; all pass: 42.
** Seen to fail (plans/c4-large-data.md): a struct copy within one bank (the destination given the source's bank).
** expect: 42 */

struct big { int a; char *p; char tag[6]; };
struct small { int x; int y; };

#define FARBIG ((struct big *) 0x032000L)       /* bank 3 */
#define FARSMALL ((struct small *) 0x032100L)

static char text[] = "data";                    /* bank 2 */
static struct big sbig = { 1, text, "stat" };
static struct big sbig2;
static struct small ssmall = { 3, 4 };

static int isbig(const struct big *b, int a, char p0, char t0)
{
    return b->a == a && b->p[0] == p0 && b->tag[0] == t0 && b->tag[4] == 0;
}

static void copyto(struct big *to, const struct big *from) { *to = *from; }

int main(void)
{
    struct big lbig = { 2, text + 1, "locl" };  /* initialised from static data, into bank 0 */
    struct big lbig2;
    struct small lsmall;
    char *lptrs[2] = { text, (char *) 0x032200L };
    struct big *bp;

    *(char *) 0x032200L = 'F';
    if (!isbig (&lbig, 2, 'a', 'l') || *lptrs[0] != 'd' || *lptrs[1] != 'F') return 1;

    /* the 12-byte struct, between each pair of banks */
    *FARBIG = sbig;                             /* 2 -> 3 */
    if (!isbig (FARBIG, 1, 'd', 's')) return 2;
    sbig2 = lbig;                               /* 0 -> 2 */
    if (!isbig (&sbig2, 2, 'a', 'l')) return 3;
    lbig2 = *FARBIG;                            /* 3 -> 0 */
    if (!isbig (&lbig2, 1, 'd', 's')) return 4;
    lbig.tag[0] = 'L';
    *FARBIG = lbig;                             /* 0 -> 3 */
    if (!isbig (FARBIG, 2, 'a', 'L')) return 5;
    sbig2 = *FARBIG;                            /* 3 -> 2 */
    if (!isbig (&sbig2, 2, 'a', 'L')) return 6;
    lbig2 = sbig;                               /* 2 -> 0 */
    if (!isbig (&lbig2, 1, 'd', 's')) return 7;

    /* through pointers, the copy's value used */
    bp = &lbig2;
    copyto (FARBIG, &sbig2);
    copyto (bp, FARBIG);
    if (!isbig (bp, 2, 'a', 'L') || !isbig (FARBIG, 2, 'a', 'L')) return 8;
    sbig.a = 9;
    if ((*bp = sbig).a != 9 || !isbig (&lbig2, 9, 'd', 's')) return 9;

    /* the 4-byte struct, through A and X */
    *FARSMALL = ssmall;                         /* 2 -> 3 */
    lsmall = *FARSMALL;                         /* 3 -> 0 */
    if (lsmall.x != 3 || lsmall.y != 4 || FARSMALL->y != 4) return 10;
    lsmall.y = 7;
    ssmall = lsmall;                            /* 0 -> 2 */
    *FARSMALL = lsmall;                         /* 0 -> 3 */
    if (ssmall.y != 7 || FARSMALL->y != 7 || FARSMALL->x != 3) return 11;
    return 42;
}
