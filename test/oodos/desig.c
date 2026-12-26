/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122: designated initializers and compound literals under OODOS. It prints the issue's three examples
** (struct p a = { .y = 2, .x = 1 }, int b[4] = { [2] = 5 } and f (&(struct p){ 1, 2 })), elements given out of
** order, a nested designator, an array of unknown size counted from its designators, and compound literals in a
** function: set again on each pass of a loop, with computed elements. test/oodos/run.sh compares what it says with
** its host build's. */
#include <stdio.h>

struct p { int x, y; };
struct line { struct p from, to; const char* name; };

static struct p a = { .y = 2, .x = 1 };
static int b[4] = { [2] = 5 };
static int c[4] = { [1] = 1, [3] = 3 };
static struct line l[2] = { [1].to.y = 9, [1].name = "second", [0] = { .name = "first", .from = { 3, 4 } } };
static long u[] = { [5] = 70000L, [2] = -2L };
static struct p* lit = &(struct p){ .y = 8 };

static int f (const struct p* q) { return q->x * 10 + q->y; }

int main (void)
{
    int i;
    unsigned k;
    printf ("a %d %d\n", a.x, a.y);
    printf ("b %d %d %d %d\n", b[0], b[1], b[2], b[3]);
    printf ("f %d\n", f (&(struct p){ 1, 2 }));
    printf ("c %d %d %d %d\n", c[0], c[1], c[2], c[3]);
    for (k = 0; k < 2; ++k) {
        printf ("l %s %d %d %d %d\n", l[k].name, l[k].from.x, l[k].from.y, l[k].to.x, l[k].to.y);
    }
    printf ("u %u", (unsigned) (sizeof u / sizeof u[0]));
    for (k = 0; k < sizeof u / sizeof u[0]; ++k) {
        printf (" %ld", u[k]);
    }
    printf ("\nlit %d %d\n", lit->x, lit->y);
    for (i = 0; i < 3; ++i) {
        struct p* q = &(struct p){ .y = i * 2, .x = i };
        int* r = (int[]){ i, i + 1, [4] = 7 };
        printf ("pass %d: %d %d, %d %d %d %d %d\n", i, q->x, q->y, r[0], r[1], r[2], r[3], r[4]);
        q->y = 99;
        r[2] = 99;
    }
    return 0;
}
