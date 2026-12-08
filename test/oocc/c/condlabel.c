/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C3(d) review F1: a "?:" whose true branch ends in a label (its "!x", "x && y", "x || y", "a < b" or a
** nested "?:") and is converted to the result's type, a long. cc65 moves the conversion in front of the true
** branch's jump to the end; the label stayed on the jump, so a path through it skipped the conversion and X, the
** high word, was what it was before. Natively the labels move onto the conversion (expr.c's MoveTrueCvt). Each
** case runs after a call that leaves X at $1234, both ways round and both signs.
** expect: 42 */
static long dirty(void) { return 0x12340000L; }
volatile int c = 1, j = 5, k = 0;
volatile long l = 1000L;
volatile unsigned char uc = 200;

static long fnot(int x)       { return c ? !x : l; }
static long fand(int x)       { return c ? (x && j) : l; }
static long forr(int x)       { return c ? (x || k) : l; }
static long fless(int x)      { return c ? (x < j) : l; }
static long fnest(int x)      { return c ? (x ? -3 : 7) : l; }
static long fnestu(int x)     { return c ? (x ? uc : -9) : l; }

int main(void)
{
    dirty(); if (fnot(5) != 0L) return 1;
    dirty(); if (fnot(0) != 1L) return 2;
    dirty(); if (fand(0) != 0L) return 3;
    dirty(); if (fand(1) != 1L) return 4;
    dirty(); if (forr(0) != 0L) return 5;
    dirty(); if (forr(2) != 1L) return 6;
    dirty(); if (fless(9) != 0L) return 7;
    dirty(); if (fless(1) != 1L) return 8;
    dirty(); if (fnest(1) != -3L) return 9;
    dirty(); if (fnest(0) != 7L) return 10;
    dirty(); if (fnestu(1) != 200L) return 11;
    dirty(); if (fnestu(0) != -9L) return 12;
    c = 0;
    dirty(); if (fnot(5) != 1000L || fnest(1) != 1000L) return 13;
    return 42;
}
