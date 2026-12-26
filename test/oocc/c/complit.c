/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122: C99's compound literals (6.5.2.5). (a) the issue's example, a literal's address passed; (b) at file
** scope, static, in another object's initializer, and with a designator; (c) in a function: a value, computed
** elements, an lvalue (a member stored to, ++), an array's element's address, a pointer from an array literal,
** sizeof an array literal of unknown size; (d) set again each time it is evaluated, in a loop; (e) const literals
** read back. Each check returns its own number; all pass: 0. The host's gcc -std=c99 builds it too and must exit 0.
** expect: 0 */

#include <string.h>

struct p { int x, y; };
struct q { struct p* pp; int n; };

/* (b) */
static int* gp = (int[]){ 1, 2, 3 };
static struct p* pp = &(struct p){ .y = 2 };
static struct q gq = { &(struct p){ 4, 5 }, 6 };
static const char* gs = (const char[]){ 'h', 'i', 0 };

static int sum (const struct p* s) { return s->x + s->y; }
static int first (const int* a) { return a[0]; }
static long lsum (const long* a, int n) { long t = 0; while (n-- > 0) { t += *a++; } return t; }

static int filescope (void)
{
    if (gp[0] != 1 || gp[1] != 2 || gp[2] != 3) return 1;
    if (pp->x != 0 || pp->y != 2) return 2;
    if (gq.pp->x != 4 || gq.pp->y != 5 || gq.n != 6) return 3;
    if (strcmp (gs, "hi") != 0) return 4;
    gp[1] = 9;
    if (gp[1] != 9) return 5;
    return 0;
}

static int blockscope (int x, int y)
{
    int v;
    int* q;
    int* e;
    struct p s;
    struct p* t;
    unsigned n;

    /* (a) */
    if (sum (&(struct p){ 1, 2 }) != 3) return 10;

    /* (c) */
    v = (int){ 5 };
    if (v != 5) return 11;
    s = (struct p){ x, y + 1 };
    if (s.x != x || s.y != y + 1) return 12;
    if ((struct p){ .y = x }.y != x) return 13;
    t = &(struct p){ 1, 2 };
    t->x = 3;
    if (t->x != 3 || t->y != 2) return 14;
    v = ++(int){ 1 };
    if (v != 2) return 15;
    e = &(int[3]){ 1, 2, x }[1];
    if (e[0] != 2 || e[1] != x) return 16;
    q = (int[]){ 4, 5 };
    if (q[0] != 4 || q[1] != 5) return 17;
    n = sizeof (int[]){ 1, 2, 3 };
    if (n != 3 * sizeof (int)) return 18;
    if (first ((int[]){ y, x }) != y) return 19;
    if (lsum ((long[]){ 70000L, x, -1L }, 3) != 69999L + x) return 20;
    if (strcmp ((char[]){ 'o', 'k', 0 }, "ok") != 0) return 21;
    return 0;
}

/* (d) */
static int loop (void)
{
    int i;
    struct p* p;
    for (i = 0; i < 3; ++i) {
        p = &(struct p){ i, 0 };
        if (p->x != i || p->y != 0) return 30 + i;
        p->y = 7;
    }
    return 0;
}

/* (e) */
static int consts (void)
{
    const int* c = (const int[]){ 10, 20, 30 };
    const struct p* cp = &(const struct p){ 8, 9 };
    if (c[0] != 10 || c[1] != 20 || c[2] != 30) return 40;
    if (cp->x != 8 || cp->y != 9) return 41;
    return 0;
}

int main (void)
{
    int r = filescope ();
    if (r == 0) r = blockscope (3, 4);
    if (r == 0) r = blockscope (-1, 100);
    if (r == 0) r = loop ();
    if (r == 0) r = consts ();
    return r;
}
