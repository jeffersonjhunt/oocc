/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#8, F3 (plans/r0-loop.md's review): a signed loop's compare, its counter and bound kept in r4-r7 by -O, was
** "lda r4; pha; pla; sec; sbc r4+2", the push and pull left when RegTrack took out the load and store between them.
** UnreadPush (src/cc65/codeopt.c) now takes them out: a word pulled back into the register that pushed it, unchanged
** between, with N/Z dead after. run.sh checks, under -O, that count's code has no PHA with a PLA straight after it.
** Here the loops must still run as many times as they should at their boundaries: bounds below, at and above the
** start, negative bounds, and bounds where the subtraction overflows (the compare's BVC and EOR #$8000): the counter
** from -32768 up to a bound of 32767 and back, and from 32767 down. Each check returns its own number; all: 42.
** expect: 42 */
#define IMIN (-32767 - 1)
unsigned count(int from, int to)
{
    int i;
    unsigned n = 0;
    for (i = from; i < to; ++i) {
        ++n;
    }
    return n;
}

int countle(int from, int to)
{
    int i, n = 0;
    for (i = from; i <= to; i += 4096) {
        ++n;
        if (i > 32767 - 4096) {
            break;
        }
    }
    return n;
}

int countdown(int from, int to)
{
    int i, n = 0;
    for (i = from; i > to; i -= 8192) {
        ++n;
        if (i < IMIN + 8192) {
            break;
        }
    }
    return n;
}

int main(void)
{
    if (count(0, 0) != 0) return 1;
    if (count(0, 1) != 1) return 2;
    if (count(0, -1) != 0) return 3;
    if (count(-5, 5) != 10) return 4;
    if (count(-10, -3) != 7) return 5;
    if (count(5, -5) != 0) return 6;
    if (count(32760, 32767) != 7) return 7;
    if (count(IMIN, -32760) != 8) return 8;
    if (count(100, IMIN) != 0) return 9;      /* 100 - IMIN overflows: V set, N clear */
    if (count(-100, 32767) != 32867U) return 10; /* -100 - 32767 overflows on the way */
    if (count(IMIN, 32767) != 65535U) return 11;
    if (countle(IMIN, 32767) != 16) return 12;
    if (countle(32767, IMIN) != 0) return 13;
    if (countle(0, 0) != 1) return 14;
    if (countdown(32767, IMIN) != 8) return 15;
    if (countdown(IMIN, 32767) != 0) return 16;
    if (countdown(1, 0) != 1) return 17;
    return 42;
}
