/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: sizeof of a local in its own initialiser (plans/oocc-on-oo2.md, the oocc bug). sizeof evaluates nothing, but
** its operand's code was made and then removed, and *p, p->c and p[0] load p, whose place on the stack isn't set until
** its value is pushed: "can't compile a local more than 255 bytes from the stack pointer", in both data models. cc65's
** own sources write "Pool* P = xmalloc (sizeof (*P));" often. Each size must be the type's. expect: 42 */

#include <stdlib.h>

struct S {
    int  a;
    long b;
    char c[10];
};

static struct S Spare;
static unsigned Asked;

static struct S* Get (unsigned Size)
{
    Asked = Size;
    return &Spare;
}

int main (void)
{
    struct S* p = Get (sizeof (*p));
    unsigned n1 = Asked;
    struct S* q = Get (sizeof (q->c) + sizeof (q[0].b));
    unsigned n2 = Asked;
    struct S* m = malloc (sizeof *m * 2);
    long l = sizeof (l) + sizeof (*p);
    char x = sizeof (x);

    if (p != &Spare || q != &Spare || m == 0) {
        return 1;
    }
    if (n1 != sizeof (struct S) || n2 != 14 || l != 4 + sizeof (struct S) || x != 1) {
        return 2;
    }
    free (m);
    return 42;
}
