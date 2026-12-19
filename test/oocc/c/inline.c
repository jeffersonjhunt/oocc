/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#126: at -O, a static function whose code is no more than 16 bytes, less its RTL, is inlined at its calls.
** What inlining could get wrong, each checked against the host's arithmetic (the same sums in Python) and against
** the function's out-of-line copy, reached through a pointer: a result of a word, a byte (zero or sign extended), a
** long and a pointer (A and X; LARGE's far pointer); a first argument in A worked on; a second argument on the stack
** the caller pushes and pops around the code; an empty body at a branch's target and as a statement's last call; an
** accessor inside a loop and inside another static function; a function with a static local, which stays a call. An
** accessor's address taken keeps its copy. run.sh checks that tiny() calls no geta(), and that geta() is not output.
** Each check returns its own number; all pass: 42. expect: 42 */

typedef struct Node Node;
struct Node {
    int           a;
    unsigned      b;
    long          l;
    unsigned char c;
    signed char   sc;
    Node*         next;
};

static Node nodes[4] = {
    { -3, 40000U, 100000L, 200, -100, &nodes[1] },
    { 7, 65535U, -70000L, 0, 127, &nodes[2] },
    { -32767 - 1, 1U, 2000000000L, 255, -128, &nodes[3] },
    { 1234, 4321U, -1L, 17, -1, 0 },
};

static int geta (const Node* n) { return n->a; }
static unsigned getb (const Node* n) { return n->b; }
static long getl (const Node* n) { return n->l; }
static unsigned char getch (const Node* n) { return n->c; }
static signed char getsc (const Node* n) { return n->sc; }
static Node* getnext (const Node* n) { return n->next; }
static int twice (int x) { return x + x; }
static int plus3 (int x) { return x + 3; }
static int first (int x, int y) { return x; }
static void nothing (void) { }
static int isneg (const Node* n) { return geta (n) < 0; }
static unsigned counter (void) { static unsigned k; return ++k; }

/* getb's address taken: its copy stays, and a direct call is still inlined */
static unsigned (*volatile pb) (const Node*) = getb;

int tiny (const Node* n)
{
    return geta (n);
}

int main (void)
{
    const Node* n;
    long sum = 0;
    unsigned u = 0;
    int i;

    if (tiny (&nodes[0]) != -3 || geta (&nodes[2]) != -32767 - 1) return 1;
    if (getb (&nodes[1]) != 65535U || getb (&nodes[0]) != pb (&nodes[0])) return 2;
    if (getl (&nodes[2]) != 2000000000L || getl (&nodes[1]) != -70000L) return 3;
    if (getch (&nodes[2]) != 255 || getch (&nodes[0]) + 1 != 201) return 4;
    if (getsc (&nodes[2]) != -128 || getsc (&nodes[3]) + 1 != 0 || getsc (&nodes[0]) * 2 != -200) return 5;
    if (getnext (&nodes[0]) != &nodes[1] || getnext (getnext (&nodes[2])) != 0) return 6;
    if (twice (-16384) != -32767 - 1 || twice (geta (&nodes[3])) != 2468) return 7;
    if (plus3 (-3) != 0 || plus3 (32000) != 32003 || plus3 (geta (&nodes[0])) != 0) return 15;
    if (first (11, 22) != 11 || first (geta (&nodes[1]), geta (&nodes[0])) != 7) return 8;

    /* Over the list: the sum of a, b, l, c and sc, and of c doubled, in Python */
    for (n = &nodes[0]; n != 0; n = getnext (n)) {
        sum += geta (n);
        sum += getb (n);
        sum += getl (n);
        sum += getch (n);
        sum += getsc (n);
        if (isneg (n)) {
            nothing ();
        }
        u += twice (getch (n));
    }
    if (sum != 2000108696L) return 9;
    if (u != 944U) return 10;

    /* A call to an empty body at a loop's end and a branch's target */
    for (i = 0; i < 3; ++i) {
        if (i == 1) {
            nothing ();
        } else {
            u += 1;
        }
        nothing ();
    }
    if (u != 946U) return 11;

    /* The static local's function stays a call: its count goes on */
    if (counter () != 1 || counter () != 2 || counter () != 3) return 12;

    /* The copies through pointers agree with the inlined code */
    for (i = 0; i < 4; ++i) {
        if (pb (&nodes[i]) != getb (&nodes[i]) || pb (&nodes[i]) != nodes[i].b) return 13;
    }
    if (isneg (&nodes[0]) != 1 || isneg (&nodes[3]) != 0) return 14;
    nothing ();
    return 42;
}
