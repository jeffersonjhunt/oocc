/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#111 (A4, the step PostStep): a post-decrement or post-increment whose old value is tested, as
** "while (count--)", done as a decrement (or increment) and a compare of the new value, not with the flags saved
** around a subtract. Counts of 0 (no pass: the count left at $FFFF), 1 and $FFFF passes; a count in a static, on the
** stack and kept in a pseudo-register; a signed count from 1 and from -1 (N, the old value's sign: "while (n-- > 0)"
** stops at once from -1); and "if (k++)" at 0, 1, $7FFF and $FFFF. Each check returns its own number; all pass:
** 42. expect: 42 */

static unsigned left;

unsigned passes (unsigned count)
{
    unsigned n = 0;
    while (count--) {
        ++n;
    }
    return n;
}

unsigned after (unsigned count)
{
    while (count--) {
    }
    return count;
}

unsigned drain (void)
{
    unsigned n = 0;
    while (left--) {
        n += 2;
    }
    return n;
}

int positive (int k)
{
    int n = 0;
    while (k-- > 0) {
        ++n;
    }
    return n;
}

int nonzero_then_step (unsigned* p)
{
    unsigned k = *p;
    int r = 0;
    if (k++) {
        r = 1;
    }
    *p = k;
    return r;
}

int main (void)
{
    unsigned k;
    if (passes (0) != 0 || passes (1) != 1 || passes (2) != 2 || passes (0xFFFFu) != 0xFFFFu) return 1;
    if (after (0) != 0xFFFFu || after (1) != 0xFFFFu || after (300) != 0xFFFFu) return 2;
    left = 0;
    if (drain () != 0 || left != 0xFFFFu) return 3;
    left = 1;
    if (drain () != 2 || left != 0xFFFFu) return 4;
    left = 1000;
    if (drain () != 2000 || left != 0xFFFFu) return 5;
    if (positive (1) != 1 || positive (0) != 0 || positive (-1) != 0 || positive (0x7FFF) != 0x7FFF) return 6;
    k = 0;
    if (nonzero_then_step (&k) != 0 || k != 1) return 7;
    if (nonzero_then_step (&k) != 1 || k != 2) return 8;
    k = 0x7FFF;
    if (nonzero_then_step (&k) != 1 || k != 0x8000u) return 9;
    k = 0xFFFF;
    if (nonzero_then_step (&k) != 1 || k != 0) return 10;
    return 42;
}
