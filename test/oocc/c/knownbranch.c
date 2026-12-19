/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#99, KnownBranch: under -O a condition's && or || made into 0 or 1 and branched on goes straight to where the
** branch goes (src/cc65/codeopt.c). Where it applies: && and ||, alone, nested and negated, on chars, ints and a
** call, in an if and in a loop. Where it must not take the value away: a condition kept in a variable and read
** after the branch on it (A and Z used afterwards), its 0 or 1 added and returned. (test/oocc/run.sh: under -O,
** branched()'s code has no "lda #$0000" or "lda #$0001" with a beq or bne straight after it.) Each check returns
** its own number; all pass: 42. expect: 42 */

static volatile char moving, sizing;
static volatile int calls;

static int key (int k) { ++calls; return k == 3; }

/* EDIT's textbox.c: if (!(WindowMoving || WindowSizing)) if (KeyboardMsg (...)) return TRUE; */
static int textkey (int k)
{
    if (!(moving || sizing))
        if (key (k))
            return 1;
    return 0;
}

static int branched (int a, int b)
{
    if (a && b)
        return 5;
    return 7;
}

static int either (int a, int b) { return (a || b) ? 11 : 13; }
static int both2 (int a, int b, int c, int d) { if ((a || b) && (c || d)) return 1; return 2; }
static int notboth (int a, int b) { if (!(a && b)) return 3; return 4; }

/* the value kept and read after the branch on it */
static int kept (int a, int b)
{
    int n = 0;
    int r = a && b;
    if (r)
        ++n;
    return r * 10 + n;
}
static int kept2 (int a, int b)
{
    int r = a || b;
    if (!r)
        return 3;
    return r + 1;
}

static int scan (const char *p, int n)
{
    int i = 0;
    while (i < n && p[i])
        ++i;
    return i;
}

int main (void)
{
    if (branched (1, 1) != 5 || branched (1, 0) != 7 || branched (0, 1) != 7 || branched (0, 0) != 7) return 1;
    if (either (0, 0) != 13 || either (2, 0) != 11 || either (0, -1) != 11 || either (1, 1) != 11) return 2;
    if (both2 (0, 1, 0, 1) != 1 || both2 (1, 0, 1, 0) != 1 || both2 (0, 0, 1, 1) != 2 || both2 (1, 1, 0, 0) != 2)
        return 3;
    if (notboth (1, 1) != 4 || notboth (0, 1) != 3 || notboth (1, 0) != 3) return 4;
    moving = 0; sizing = 0; calls = 0;
    if (textkey (3) != 1 || textkey (4) != 0 || calls != 2) return 5;
    moving = 1;
    if (textkey (3) != 0 || calls != 2) return 6;
    moving = 0; sizing = (char) 0x80;
    if (textkey (3) != 0 || calls != 2) return 7;
    if (kept (1, 1) != 11 || kept (1, 0) != 0 || kept (0, 5) != 0) return 8;
    if (kept2 (0, 0) != 3 || kept2 (0, 9) != 2 || kept2 (-1, 0) != 2) return 9;
    if (scan ("abc", 5) != 3 || scan ("abc", 2) != 2 || scan ("", 4) != 0) return 10;
    return 42;
}
