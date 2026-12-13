/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: C99's declarations after statements, and in a for's first clause. Each makes its space on the stack
** where it is and the block's end drops it, so every way out of a block (its end, break, continue, return, goto)
** must leave the stack as it found it: each function is called many times in a loop, where a byte left behind or
** taken would crash. Checked: a declaration after statements at a function's top level and in a block, started by a
** type, a qualifier, a storage class (static, register), a struct and a typedef's name, beside _Static_assert; its
** scope (an outer name used before it in the block, shadowed after it, and seen again after the block); a for's
** declarations (two of them, one a struct), their scope ending with the loop, a nested for of the same name, break,
** continue and return inside; a goto back over a declaration (run again each time) and one forward past one into
** its scope; a switch whose case labels follow declarations (the selector's jump makes their space), and one with a
** declaration at the top of its block. Each check returns its own number; all pass: 42. expect: 42 */

typedef struct { int a, b; } pair;
static int calls;

static int top (int n)
{
    int s = n;
    ++calls;
    int t = s * 2;
    s += t;
    const int k = 5;
    pair p;
    p.a = s;
    p.b = k;
    static int st = 100;
    ++st;
    register int r = p.a + p.b;
    _Static_assert (sizeof (pair) == 2 * sizeof (int), "pair");
    struct q { long l; } q;
    q.l = 70000L;
    return r + (int) (q.l - 70000L) + (st > 100);
}

static int shadow (int x)
{
    int y = x;                  /* the parameter */
    {
        y += x;                 /* still the parameter */
        int x = 1000;
        y += x;                 /* the block's */
        {
            int z = x + 1;
            y += z;
            int x = 7;
            y += x;
        }
        y += x;                 /* the block's again */
    }
    y += x;                     /* the parameter again */
    return y;
}

static int forscope (int n)
{
    int i = 500;
    int s = 0;
    for (int i = 0, j = 10; i < n; ++i, --j) {
        s += i * j;
    }
    if (i != 500) return -1;
    for (pair p = { 1, 2 }; p.a < 4; ++p.a) {
        s += p.a + p.b;
    }
    for (int i = 0; i < 3; ++i) {
        for (int i = 0; i < 2; ++i) {
            s += 100;
        }
        int k = i;
        if (k == 1) continue;
        s += k;
    }
    for (int i = 0; ; ++i) {
        long big = i;
        if (big == 3) break;
        s += 1;
    }
    for (int i = 0; i < 10; ++i) {
        int w = i * 3;
        if (w > 20) return s + i + i;
    }
    return -2;
}

static int loops (int n)
{
    int s = 0;
    while (n > 0) {
        --n;
        int a = n;
        if (a == 2) continue;
        char b = (char) a;
        if (b == 7) break;
        s += a + b;
    }
    do {
        int c = s;
        s = c + 1;
        long d = c;
        if (d > 0) break;
    } while (1);
    return s;
}

static int gotos (int n)
{
    int count = 0;
again:
    ++count;
    int x = count * 10;         /* run again on each goto back */
    if (count < n) goto again;
    if (x != n * 10) return -1;
    goto past;
    {
        int unused = 3;
        count += unused;
    }
    int y;
past:
    y = 4;                      /* in y's scope, its declaration skipped */
    return count + x + y;
}

static int sw (int v)
{
    int r = 0;
    switch (v) {
        case 1:
            r = 1;
            int a = 10;
            r += a;
            /* FALLTHROUGH */
        case 2:
            a = 20;             /* in a's scope, reached past its declaration */
            r += a;
            long b = 3;
            r += (int) b;
            break;
        case 3:
            r = 30;
            int c[4];
            c[0] = 1;
            c[3] = 2;
            r += c[0] + c[3];
            break;
        default:
            r = -5;
            break;
    }
    return r;
}

static int swtop (int v)
{
    switch (v) {
        int y;
        case 1:
            y = 3;
            return y;
        case 2: {
            int z = 4;
            return z;
        }
    }
    return 0;
}

int main (void)
{
    int i;
    int t = 0;
    for (i = 0; i < 300; ++i) {
        t = top (3);
    }
    if (t != 9 + 5 + 1) return 1;
    if (calls != 300) return 2;
    for (i = 0; i < 300; ++i) {
        t = shadow (2);
    }
    if (t != 2 + 2 + 1000 + 1001 + 7 + 1000 + 2) return 3;
    for (i = 0; i < 300; ++i) {
        t = forscope (4);
    }
    /* 0 + 9 + 16 + 21 = 46; p: 3 + 4 + 5 = 12; nested: 600 + 0 + 2 = 602; 3; then 7 + 7 */
    if (t != 46 + 12 + 602 + 3 + 14) return 4;
    if (forscope (0) != 0 + 12 + 602 + 3 + 14) return 5;
    for (i = 0; i < 300; ++i) {
        t = loops (10);
    }
    /* n from 9: 9 + 9 = 18, then 8: 16 (2 skipped, 7 breaks before) -> 18 + 16 = 34; then + 1 */
    if (t != 35) return 6;
    for (i = 0; i < 300; ++i) {
        t = gotos (5);
    }
    if (t != 5 + 50 + 4) return 7;
    for (i = 0; i < 300; ++i) {
        t = sw (1) + sw (2) + sw (3) + sw (9);
    }
    if (sw (1) != 1 + 10 + 20 + 3) return 8;
    if (sw (2) != 23) return 9;
    if (sw (3) != 33) return 10;
    if (sw (9) != -5) return 11;
    for (i = 0; i < 300; ++i) {
        t = swtop (1) + swtop (2) + swtop (3);
    }
    if (t != 7) return 12;
    int late = t * 6;
    if (late != 42) return 13;
    return late;
}
