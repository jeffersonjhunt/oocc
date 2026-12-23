/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#127: at -O2 (here by #pragma optimize, in every run) a counted loop's body is made twice and the loop tests
** once a pair. What that could get wrong, each against the host's arithmetic (the same sums in Python): an odd count
** and an even one, none at all (the bound already passed), a count known only at run time (0, 1, 2, 3 and more), the
** counter's value after the loop, each form (for with <, > and !=, up and down; while (n--)), a char counter, a
** bound in a variable, a body whose last statement is an if (its end is the step's), a return out of the body, a
** loop within a loop, the inner one unrolled, and one with both unrolled. And the loops left as they were, which must still be right: a break, a
** continue, a body that steps the counter itself; and the form with a test before each body, where the counter's or
** the bound's address is made (before the loop, or after it) and the body changes it through a pointer. run.sh
** checks that twice()'s loop calls mark() twice in its code, and once()'s, with a break, once.
** And while (n--) whose body never names n, its count halved and no n-- between the bodies: odd, even and no
** counts, at run time, n after the loop (all ones, as C leaves it), unsigned and signed chars (their halving
** unsigned, of their own width), loops within loops both halved, and n's address made, the test kept before each
** body. run.sh checks that halve() halves n in place (n loaded, shifted right and stored back, twice) and whiledown(),
** whose body reads n, doesn't. And the loops left alone because they would go wrong (pull request 167's review): a
** goto out of a while (n--) whose body never names n (n at the label as C has it) and of a for; a goto into a body
** (a label in it); a signed char counter against an unsigned bound with < and > (127 wraps to -128, 65408 unsigned,
** and the loop ends there, not at the bound); and a return out of a halved loop, which is unrolled and right.
** Each check returns its own number; all pass: 42. expect: 42 */

#pragma optimize (2)

static unsigned marks;

void mark (unsigned i)
{
    marks = marks * 31u + i + 1u;
}

/* for (i = 0; i < n; ++i), n at run time; i after it */
unsigned twice (unsigned n, unsigned* last)
{
    unsigned i;
    marks = 0;
    for (i = 0; i < n; ++i) {
        mark (i);
    }
    *last = i;
    return marks;
}

/* the same with a break: not unrolled */
unsigned once (unsigned n, unsigned stop)
{
    unsigned i;
    marks = 0;
    for (i = 0; i < n; ++i) {
        if (i == stop) {
            break;
        }
        mark (i);
    }
    return marks + i;
}

/* a constant bound, odd and even; and one already passed */
unsigned upconst (unsigned from)
{
    unsigned s = 0;
    unsigned i;
    for (i = from; i < 7; i++) {
        s = s * 3u + i;
    }
    for (i = from; i < 8; ++i) {
        s = s * 5u + i;
    }
    return s + i;
}

/* down, with > and with !=, signed; the counter after it */
int down (int from, int to)
{
    int s = 0;
    int i;
    for (i = from; i > to; --i) {
        s = s * 3 + i;
    }
    s += i * 7;
    for (i = from; i != to; i--) {
        s = s * 5 - i;
    }
    return s + i;
}

/* != up, a char counter that wraps on the way (a bound below the start) */
unsigned charne (unsigned char from, unsigned char to)
{
    unsigned s = 0;
    unsigned char c;
    for (c = from; c != to; ++c) {
        s = s * 7u + c;
    }
    return s + c;
}

/* while (n--): n at run time, read in the body, and after it */
unsigned whiledown (unsigned n, unsigned* after)
{
    unsigned s = 0;
    while (n--) {
        s = s * 3u + n;
    }
    *after = n;
    return s;
}

/* a char counted down, a body whose last statement is an if */
unsigned charwhile (unsigned char n)
{
    unsigned s = 1;
    while (n--) {
        if (n % 3u == 0u) {
            s = s * 5u + n;
        }
    }
    return s + n;
}

/* a for whose body ends in an if, taken now and then: the if's way round goes to the step after the copy it is in */
unsigned forif (unsigned n)
{
    unsigned s = 1;
    unsigned i;
    for (i = 0; i < n; ++i) {
        if (i % 3u == 1u) {
            s = s * 5u + i;
        }
    }
    return s + i;
}

/* the bound in a variable, a body ending in an if, a return out of it */
int find (const int* a, int n, int key)
{
    int i;
    for (i = 0; i < n; ++i) {
        if (a[i] == key) {
            return i;
        }
    }
    return -1;
}

/* a loop within a loop, both counted: the inner one unrolled */
unsigned nested (unsigned rows, unsigned cols)
{
    unsigned s = 0;
    unsigned r, c;
    for (r = 0; r < rows; ++r) {
        for (c = 0; c < cols; ++c) {
            s = s * 3u + r * 16u + c;
        }
        s ^= r;
    }
    return s;
}

/* a loop within a loop, both unrolled: the inner one's two forms chosen in each copy of the outer body */
unsigned nested2 (unsigned rows, unsigned cols)
{
    unsigned s = 0;
    unsigned r, c;
    for (r = 0; r < rows; ++r) {
        for (c = 0; c < cols; ++c) {
            s += c;
        }
    }
    return s * 7u + r;
}

/* not unrolled: a continue; a body that steps the counter */
unsigned skipped (unsigned n)
{
    unsigned s = 0;
    unsigned i;
    for (i = 0; i < n; ++i) {
        if (i & 2) {
            continue;
        }
        s = s * 3u + i;
    }
    for (i = 0; i < n; ++i) {
        s = s * 5u + i;
        if (i == 4) {
            i += 3;
        }
    }
    return s;
}

/* the counter's address made before the loop: changed through it in the body */
unsigned viaptr (unsigned n)
{
    unsigned s = 0;
    unsigned i;
    unsigned* p = &i;
    for (i = 0; i < n; ++i) {
        s = s * 3u + i;
        if (i == 3) {
            *p = 6;
        }
    }
    return s + i;
}

/* the bound's address made after the loop, which runs again: the body changes the bound */
unsigned boundptr (unsigned n)
{
    unsigned s = 0;
    unsigned* p = 0;
    unsigned round;
    unsigned i;
    for (round = 0; round < 2; ++round) {
        for (i = 0; i < n; ++i) {
            s = s * 3u + i;
            if (p != 0 && i == 2) {
                *p = 4;
            }
        }
        p = &n;
    }
    return s + i;
}

/* while (n--) with n's address made after the loop, the body changing it through the pointer the next time */
unsigned whileptr (unsigned n)
{
    unsigned s = 0;
    unsigned* p = 0;
    unsigned round;
    unsigned k;
    for (round = 0; round < 2; ++round) {
        k = n;
        while (k--) {
            s = s * 3u + k;
            if (p != 0 && k == 5) {
                *p = 2;
            }
        }
        p = &k;
        n = 9;
    }
    return s;
}

/* while (n--), the body never naming n: the count halved; n read after it */
unsigned halve (unsigned n, unsigned* after)
{
    unsigned s = 0;
    unsigned j = 0;
    while (n--) {
        s = s * 3u + j;
        ++j;
    }
    *after = n;
    return s + j;
}

/* the same with an unsigned char, n after it 255 */
unsigned charhalve (unsigned char n)
{
    unsigned s = 1;
    unsigned j = 0;
    while (n--) {
        s = s * 5u + j;
        j += 3u;
    }
    return s + n;
}

/* and a signed char, n after it -1 */
unsigned schalve (signed char n)
{
    unsigned s = 0;
    unsigned j = 1;
    while (n--) {
        s = s * 7u + j;
        ++j;
    }
    return s + (unsigned) (int) n;
}

/* halved, with n's address made after the loop, the body changing it through the pointer the next time */
unsigned halveptr (unsigned n)
{
    unsigned s = 0;
    unsigned j = 0;
    unsigned* p = 0;
    unsigned round;
    unsigned k;
    for (round = 0; round < 2; ++round) {
        k = n;
        j = 0;
        while (k--) {
            s = s * 3u + j;
            if (p != 0 && j == 2u) {
                *p = 1;
            }
            ++j;
        }
        p = &k;
        n = 7;
    }
    return s + j;
}

/* a halved loop within a halved loop */
unsigned halve2 (unsigned rows, unsigned cols)
{
    unsigned s = 0;
    unsigned t = 0;
    unsigned c;
    while (rows--) {
        c = cols;
        while (c--) {
            s = s * 5u + t;
            ++t;
        }
        s += 7u;
    }
    return s * 3u + t;
}

/* a goto out of a while (n--) whose body never names n: n at the label is the count's, not halved */
static int seen (unsigned j, unsigned stop)
{
    return j == stop;
}

unsigned left (unsigned n, unsigned stop)
{
    unsigned j = 0;
    while (n--) {
        if (seen (j, stop)) {
            goto found;
        }
        ++j;
    }
    return 999u;
found:
    return n * 100u + j;
}

/* a goto out of a for */
unsigned forleft (unsigned n, unsigned stop)
{
    unsigned s = 0;
    unsigned i;
    for (i = 0; i < n; ++i) {
        if (i * 3u == stop) {
            goto out;
        }
        s = s * 3u + i;
    }
    return s;
out:
    return s + 1000u * i;
}

/* a goto into a while's body */
unsigned into (unsigned n)
{
    unsigned s = 0;
    unsigned k = 0;
    if (n > 5u) {
        goto mid;
    }
    while (n--) {
        s = s * 3u + k;
mid:
        ++k;
    }
    return s * 7u + k + n;
}

/* a return out of a halved while (n--) */
unsigned retin (unsigned n, unsigned stop)
{
    unsigned s = 1;
    unsigned j = 0;
    while (n--) {
        s = s * 5u + j;
        if (j == stop) {
            return s;
        }
        ++j;
    }
    return s + 100u;
}

/* a signed char counter against an unsigned bound: compared as unsigned, it ends where it wraps */
unsigned sc (void)
{
    signed char v;
    unsigned n = 0;
    for (v = 100; v < 201u; ++v) {
        ++n;
    }
    return n;
}

unsigned sclt (signed char from, unsigned to)
{
    signed char v;
    unsigned s = 0;
    for (v = from; v < to; ++v) {
        s = s * 3u + (unsigned char) v;
    }
    return s;
}

unsigned scgt (signed char from, unsigned to)
{
    signed char v;
    unsigned s = 0;
    for (v = from; v > to; --v) {
        s = s * 3u + (unsigned char) v;
    }
    return s;
}

int main (void)
{
    static const int a[9] = { 4, -2, 9, 9, 0, 31, -7, 12, 5 };
    unsigned last;
    unsigned after;
    unsigned k, sum;

    if (twice (0, &last) != 0u || last != 0u) return 1;
    if (twice (1, &last) != 1u || last != 1u) return 2;
    if (twice (2, &last) != 33u || last != 2u) return 3;
    if (twice (3, &last) != 1026u || last != 3u) return 4;
    if (twice (10, &last) != 55461u || last != 10u) return 5;
    if (once (10, 5) != 3080u || once (10, 0) != 0u || once (3, 7) != 1029u) return 6;
    if (upconst (0) != 59299u || upconst (5) != 2795u || upconst (9) != 9u) return 7;
    if (down (5, 0) != 1728 || down (0, 0) != 0 || down (-1, -4) != -5716) return 8;
    if (charne (250, 3) != 865u || charne (3, 3) != 3u || charne (0, 5) != 471u) return 9;
    if (whiledown (0, &after) != 0u || after != 65535u) return 10;
    if (whiledown (1, &after) != 0u || after != 65535u) return 11;
    if (whiledown (2, &after) != 3u || after != 65535u) return 12;
    if (whiledown (3, &after) != 21u || after != 65535u) return 13;
    if (whiledown (9, &after) != 8276u || after != 65535u) return 14;
    for (k = 0, sum = 0; k < 20; ++k) {
        sum = sum * 3u + charwhile ((unsigned char) k);
    }
    if (sum != 10176u) return 15;
    for (k = 0, sum = 0; k < 20; ++k) {
        sum = sum * 3u + forif (k);
    }
    if (sum != 25940u) return 25;
    if (find (a, 9, 4) != 0 || find (a, 9, -2) != 1 || find (a, 9, 9) != 2 || find (a, 9, 5) != 8) return 16;
    if (find (a, 9, 1) != -1 || find (a, 0, 4) != -1 || find (a, 8, 5) != -1) return 17;
    if (nested (3, 5) != 46935u || nested (0, 5) != 0u || nested (4, 0) != 0u || nested (1, 1) != 0u) return 18;
    if (nested2 (3, 5) != 213u || nested2 (0, 5) != 0u || nested2 (4, 0) != 4u || nested2 (1, 1) != 1u) return 23;
    if (nested2 (5, 4) != 215u) return 24;
    if (skipped (9) != 34008u || skipped (0) != 0u) return 19;
    if (viaptr (8) != 69u || viaptr (2) != 3u || viaptr (0) != 0u) return 20;
    if (boundptr (6) != 14521u || boundptr (1) != 1u) return 21;
    if (whileptr (8) != 15885u || whileptr (0) != 2721u) return 22;
    for (k = 0, sum = 0; k < 21; ++k) {
        sum = sum * 3u + halve (k, &after);
        if (after != 65535u) return 26;
    }
    if (sum != 37044u || halve (300, &after) != 2610u || after != 65535u) return 27;
    for (k = 0, sum = 0; k < 21; ++k) {
        sum = sum * 3u + charhalve ((unsigned char) k);
    }
    if (sum != 54068u || charhalve (254) != 29425u || charhalve (255) != 15795u) return 28;
    for (k = 0, sum = 0; k < 21; ++k) {
        sum = sum * 3u + schalve ((signed char) k);
    }
    if (sum != 6555u || schalve (127) != 63551u) return 29;
    if (halveptr (5) != 4720u || halveptr (0) != 22u || halveptr (6) != 14521u) return 30;
    for (k = 0, sum = 0; k < 25; ++k) {
        sum = sum * 3u + halve2 (k / 5u, k % 5u);
    }
    if (sum != 17758u || halve2 (3, 0) != 63u || halve2 (0, 3) != 0u) return 31;
    if (left (8, 2) != 502u || left (8, 9) != 999u || left (7, 6) != 6u || left (0, 0) != 999u ||
        left (9, 4) != 404u) return 32;
    if (forleft (10, 9) != 3005u || forleft (10, 7) != 14757u || forleft (0, 0) != 0u || forleft (5, 12) != 4018u) return 33;
    if (into (3) != 37u || into (8) != 34420u || into (0) != 65535u || into (6) != 3807u) return 34;
    if (retin (9, 4) != 3319u || retin (9, 20) != 43677u || retin (0, 0) != 101u || retin (4, 3) != 663u) return 35;
    if (sc () != 28u || sclt (100, 201) != 30494u || sclt (5, 8) != 70u || sclt (-3, 4) != 0u) return 36;
    if (scgt (-1, 201) != 9408u || scgt (-1, 65534u) != 255u || scgt (10, 3) != 10387u) return 37;
    return 42;
}
