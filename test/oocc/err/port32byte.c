/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#175: a value of a wider type stored into a one-byte enum, which is an int on a 32-bit machine. With
** -W +port32 each line marked WARN must warn, and no other; without it, nothing; with --int-enums (every enum an
** int) nothing either (test/oocc/run.sh). */
enum dir { NORTH, EAST, SOUTH, WEST };
enum wide { W0, W1 = 1000 };
typedef enum { IDLE, RUN, DEAD } state_t;
struct mobj { enum dir d; state_t s; };
static struct mobj g = { 300 };     /* a static struct's initialiser */             /* WARN */
void go(enum dir d);
enum dir pick(int i)
{
    return i;                       /* a return */                                  /* WARN */
}
int main(void)
{
    int i = 2, j = 5;
    unsigned u = 3;
    enum wide w = W1;
    enum dir d = i;                 /* an initialiser */                            /* WARN */
    enum dir d2 = 300;              /* a constant out of range */                   /* WARN */
    struct mobj m;
    struct mobj* p = &m;
    enum dir t[2] = { 1, 300 };     /* an aggregate's */                            /* WARN */
    enum dir a[4];
    int k = 1;
    d = i;                          /* an assignment */                             /* WARN */
    d = u;                          /* an unsigned */                               /* WARN */
    d = -1;                         /* a negative constant into an unsigned byte */ /* WARN */
    d = 256;                        /* a constant one past */                       /* WARN */
    m.s = i + 1;                    /* a member, a typedef's */                     /* WARN */
    m.d = j;                                                                        /* WARN */
    go(i);                          /* an argument */                               /* WARN */
    d += i;                         /* a compound assignment */                     /* WARN */
    d |= i;                                                                         /* WARN */
    d *= i;                                                                         /* WARN */
    p->d = i;                       /* through a pointer */                         /* WARN */
    a[k] = i;                       /* an array element */                          /* WARN */
    d = j ? i : EAST;               /* an arm that may not fit */                   /* WARN */
    d = w;                          /* a wider enum */                              /* WARN */
    return d + d2 + m.s + m.d + pick(j) + g.d + t[1] + a[k];
}
