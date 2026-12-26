/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#213: a block-scope compound literal has automatic storage (C99 6.5.2.5p6): each call of the function has its
** own object. (a) down() holds a pointer to its own literals, a struct and an array of unknown size with computed
** elements, across a recursive call, and checks that the outer values are unchanged; (b) sum() takes a literal as its
** second argument, after the first is pushed, whose element is a recursive call that makes the same literal: the
** outer element given before it must be kept. With one object for every call (oocc#122's D1), the inner calls set it
** under the outer one. Each check returns its own number; all pass: 0. The host's gcc -std=c99 builds it too and must
** exit 0. expect: 0 */

struct p { int x, y; };

static int down (int n)
{
    struct p* mine = &(struct p){ n, n * 2 };
    int* row = (int[]){ n, n + 1, n * 3 };
    int r;
    if (n > 0) {
        r = down (n - 1);
        if (r != 0) {
            return r;
        }
    }
    if (mine->x != n || mine->y != n * 2) return 1;
    if (row[0] != n || row[1] != n + 1 || row[2] != n * 3) return 2;
    return 0;
}

static int add (int a, const struct p* q)
{
    return a + q->x + q->y;
}

static int sum (int n)
{
    if (n == 0) {
        return 0;
    }
    /* n + n + sum (n - 1): the struct's x is n, set before its y's call */
    return add (n, &(struct p){ n, sum (n - 1) });
}

int main (void)
{
    int r = down (4);
    if (r != 0) {
        return r;
    }
    if (sum (5) != 30) {
        return 3;
    }
    return 0;
}
