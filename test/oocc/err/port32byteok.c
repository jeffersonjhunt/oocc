/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#175: look-alikes of port32byte.c's lines that are safe: the value fits the byte, or isn't wider. With
** -W +port32 this file must compile with no message at all (test/oocc/run.sh). */
enum dir { NORTH, EAST, SOUTH, WEST };
typedef enum { IDLE, RUN, DEAD } state_t;
struct mobj { enum dir d; state_t s; };
static struct mobj g = { 255 };     /* a constant in range */
void go(enum dir d);
enum dir pick(int i)
{
    return i & 3;                   /* what & leaves */
}
int main(void)
{
    int i = 2, j = 5;
    char c = 1;
    unsigned char uc = 2;
    enum dir d = SOUTH;             /* an enumerator */
    enum dir d2 = 255;              /* a constant in range */
    struct mobj m;
    struct mobj* p = &m;
    enum dir t[2] = { 1, 255 };
    enum dir a[4];
    int k = 1;
    state_t s = RUN;
    d = 2;
    d = c;                          /* not wider */
    d = uc;
    d = i < j;                      /* a comparison: 0 or 1 */
    d = !i;
    d = i && j;
    d = i || j;
    d = (enum dir) i;               /* a cast meant */
    d = j ? NORTH : WEST;           /* arms that fit */
    d = j ? (i & 1) : EAST;
    d = s;                          /* one byte to another */
    m.d = d;
    m.s = s;
    go(EAST);
    go(i > 3);
    d += 1;                         /* a constant that fits */
    d++;
    d |= 2;
    d *= 2;
    d |= i & 3;                     /* what & leaves */
    p->d = i & 3;
    a[k] = i > 1;
    return d + d2 + m.s + m.d + pick(j) + g.d + t[1] + a[k];
}
