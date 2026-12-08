/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 stage's step 3 (plans/r0-loop.md): -O's PromoteSlots (src/cc65/codeopt816.c) keeps a function's
** values used in loops in r4-r7, callee-saved (spec/abi-65816.md section 5), for the whole function: saved at its
** entry, put back before it returns. Each function here with a loop has its values moved (checked in its -O
** output when the file was written), and each check returns its own number; all pass: 42.
** - 1, 2: a caller that keeps its values there calls, in its loop, a callee that keeps its own there: the callee
**   must save the caller's and put them back.
** - 3: a recursive function, each level's values there across the calls to the next.
** - 4: a callee that returns from inside its loop, by the jump to its return: it must put the caller's values
**   back on that path too.
** - 5: a function whose local's address is taken: the local is changed through the address and by name in the
**   loop, so it must stay on the stack (no move for a function with a TSC-made address).
** - 6: a call in a loop, two deep, whose arguments are stored into a frame made for them (a variadic callee): the
**   frame's words are the callee's arguments, read from the stack, so they must not move.
** - 7: a char counter, its byte stored with A 8 bits wide, and an int beside it.
** - 8: a long argument and a pointer argument counted and walked, as liboofs's CRC loop's.
** - 9: "while (n--)" on a long, DecLong's form, from 65538: the low word's borrow inside the loop (twice), and
**   the way out at 0, n then -1 (review F1: the differential's programs seldom reach it).
** Seen to fail with -O against passes broken in a scratch copy (plans/r0-loop.md, progress).
** expect: 42 */

static int calls;

/* the callee: its p, n and s moved */
static long sum(const int *p, int n)
{
    long s = 0;
    ++calls;
    while (n--) {
        s += *p++;
    }
    return s;
}

static const int tab[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };

/* 1, 2: the caller, its t, q and i moved, the callee called in the loop */
static long outer(const int *a, int n)
{
    long t = 0;
    const int *q = a;
    int i;
    for (i = 0; i < n; ++i) {
        t += sum(q, 3) * 1000L + i;
        ++q;
    }
    return t;
}

/* 3: recursion, each level's acc and i moved */
static int rec(int depth, int n)
{
    int acc = 0;
    int i;
    for (i = 0; i < n; ++i) {
        acc += i;
        if (depth > 0) {
            acc += rec(depth - 1, n);
        }
        acc += i;
    }
    return acc + depth;
}

/* 4: a return from inside the loop */
static int find(const int *p, int n, int v)
{
    int i;
    for (i = 0; i < n; ++i) {
        if (p[i] == v) {
            return i;
        }
    }
    return -1;
}

static int finder(const int *p, int n)
{
    int s = 0;
    int k;
    for (k = 0; k < n; ++k) {
        s += find(p, 10, p[k]) * 3 + k;
    }
    return s;
}

/* 5: a local's address taken */
static int addr(int n)
{
    int v = 0;
    int *pv = &v;
    int i;
    for (i = 0; i < n; ++i) {
        *pv += i;
        v += 2;
    }
    return v;
}

/* 6: a variadic callee, its arguments in a frame stored into, in a loop two deep */
static int vsum(int n, ...);
static int nested(int n)
{
    int s = 0;
    int i, j;
    for (i = 0; i < n; ++i) {
        for (j = 0; j < n; ++j) {
            s += vsum(3, i, j, i + j);
        }
    }
    return s;
}

static int vsum(int n, ...)
{
    int *ap = &n + 1;
    int s = 0;
    while (n--) {
        s += *ap++;
    }
    return s;
}

/* 7: a char counter beside an int */
static int chars(void)
{
    unsigned char c;
    int s = 0;
    for (c = 250; c != 4; ++c) {
        s += c;
    }
    return s;
}

/* 8: a long count and a pointer, liboofs's CRC loop's shape */
static unsigned long walk(unsigned long acc, const unsigned char *p, unsigned long n)
{
    while (n--) {
        acc = (acc >> 8) ^ ((acc ^ *p++) & 0xFF) * 0x01010101UL;
    }
    return acc;
}

static const unsigned char bytes[9] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };

static unsigned long walkref(unsigned long acc, const unsigned char *p, unsigned long n)
{
    volatile unsigned long a = acc;
    unsigned long k;
    for (k = 0; k != n; k++) {
        a = (a >> 8) ^ ((a ^ p[(unsigned) k]) & 0xFF) * 0x01010101UL;
    }
    return a;
}

/* 9: a long counted down across its low word's borrow */
static unsigned long cnt(unsigned long n, const unsigned char *p, unsigned long *left)
{
    unsigned long k = 0;
    while (n--) {
        k += *p;
    }
    *left = n;
    return k;
}

static const unsigned char one = 1;

int main(void)
{
    long t;
    calls = 0;
    t = outer(tab, 8);
    /* sum(q, 3) = 3 q[0] + 3, so t = 1000 * (6 + 9 + ... + 27) + 28 */
    if (t != 132028L) return 1;
    if (calls != 8) return 2;
    /* rec(0, n) = n(n-1); rec(d, n) = n(n-1) + n rec(d-1, n) + d */
    if (rec(0, 4) != 12) return 3;
    if (rec(2, 4) != 12 + 4 * (12 + 4 * 12 + 1) + 2) return 3;
    /* find(tab, 10, tab[k]) = k, so the sum is 4k */
    if (finder(tab, 10) != 4 * 45) return 4;
    if (addr(5) != 10 + 10) return 5;
    /* the sum over i, j < 4 of 2(i + j) */
    if (nested(4) != 96) return 6;
    if (chars() != 250 + 251 + 252 + 253 + 254 + 255 + 0 + 1 + 2 + 3) return 7;
    if (walk(0x12345678UL, bytes, 9) != walkref(0x12345678UL, bytes, 9)) return 8;
    if (walk(0xFFFFFFFFUL, bytes, 0) != 0xFFFFFFFFUL) return 8;
    {
        unsigned long left;
        if (cnt(65538UL, &one, &left) != 65538UL || left != 0xFFFFFFFFUL) return 9;
        if (cnt(0, &one, &left) != 0 || left != 0xFFFFFFFFUL) return 9;
    }
    return 42;
}
