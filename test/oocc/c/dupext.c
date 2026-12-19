/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#99, DupExt: under -O a conversion done twice in a row, "and #$00FF" or a signed char's extension ("and #$00FF /
** eor #$0080 / sec / sbc #$0080"), is done once (src/cc65/codeopt.c). Where it applies: a char compared (EDIT's
** textbox.c: *cp != '\n'), a signed char compared with -1 and tested for < 0 (the flags read after it), over every
** value. Where it must not: an extension then a different conversion (a signed char made unsigned), and two paths
** joining at the second conversion, one of them bringing a value the first didn't make (?: of a signed and an
** unsigned char made signed: either() returns 5 against a compiler, made in a scratch copy, whose step ignores the
** label). (test/oocc/run.sh: under -O, isnl() and isminus() have no conversion twice in a row.)
** Each check returns its own number; all pass: 42. expect: 42 */

static volatile int k1 = 1, k0 = 0;

int isnl (const char *cp, int i) { return cp[i] != '\n'; }
int isminus (const signed char *p) { return *p == -1; }
int negative (const signed char *p) { signed char c = *p; return c < 0; }
int unsign (const signed char *p) { int v = *p; return (unsigned char) v; }
int either (int k, const signed char *p, const unsigned char *q) { return (signed char) (k ? *p : *q); }

int main (void)
{
    static const char line[] = "ab\ncd";
    signed char s[256];
    unsigned char u[256];
    int i;
    if (isnl (line, 0) != 1 || isnl (line, 2) != 0 || isnl (line, 4) != 1) return 1;
    for (i = 0; i < 256; ++i) {
        s[i] = (signed char) (i - 128);
        u[i] = (unsigned char) i;
    }
    for (i = 0; i < 256; ++i) {
        int v = i - 128;
        if (isminus (&s[i]) != (v == -1)) return 2;
        if (negative (&s[i]) != (v < 0)) return 3;
        if (unsign (&s[i]) != (v & 0xFF)) return 4;
        if (either (k1, &s[i], &u[i]) != v) return 5;
        if (either (k0, &s[i], &u[i]) != (i < 128 ? i : i - 256)) return 6;
    }
    return 42;
}
