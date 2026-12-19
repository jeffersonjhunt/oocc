/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#99, DeadBank: under -O in LARGE a pointer's bank loaded into X and not used ("lda r4+2 / tax" before
** "lda [r4]", the pointer kept in r4-r7) goes (src/cc65/codeopt.c), where X is dead on every path, loops followed,
** and through a call to a C function whose prototype passes nothing in X. Where it applies: D-Flat's GetTextLine, a
** line's length in a loop, then a call taking an int. Where X is used after and must stay: after the same loop, the
** pointer passed to a function taking a pointer (in A and X), and returned (in A and X).
** (test/oocc/run.sh: under -O in LARGE, line()'s code before its first call has no "lda rN+2 / tax / lda [rN]".)
** rest() fails (3) against a compiler whose calls never take X, made in a scratch copy.
** Each check returns its own number; all pass: 42. expect: 42 */

struct win { int top; char *text; };

static char pool[64];
static int used;

static char *alloc (int n) { char *r = pool + used; used += n; return r; }
static int far_len (const char *p) { int n = 0; while (*p++) ++n; return n; }
/* a long result's high word in X: another bank than the text's, left in X before the call that takes the pointer */
static volatile long other = 0x00050000L;
static int junk (void) { return (int) other; }
static long xjunk (void) { return other; }

/* D-Flat's GetTextLine: the line's length, then a copy of it in a new block */
char *line (struct win *w, int off)
{
    char *cp = w->text + off;
    int len = 0;
    char *r, *q;
    while (*cp && *cp != '\n') {
        ++len;
        ++cp;
    }
    q = r = alloc (len + 1);
    cp -= len;
    while (len--)
        *q++ = *cp++;
    *q = 0;
    return r;
}

/* the pointer read after the loop: passed in A and X, then read again */
int rest (struct win *w, int off)
{
    char *cp = w->text + off;
    int len = 0, n;
    while (*cp && *cp != ' ') {
        ++len;
        ++cp;
    }
    n = junk () + (int) xjunk ();
    n += far_len (cp);
    cp -= len;
    while (len--)
        n += *cp++;
    return n;
}
const char *skip (struct win *w, int off)
{
    const char *cp = w->text + off;
    while (*cp == ' ')
        ++cp;
    return cp;
}
int main (void)
{
    static char text[] = "first\nsecond line  x.y";
    struct win w;
    char *l;
    w.top = 0;
    w.text = text;
    l = line (&w, 6);
    if (l[0] != 's' || l[5] != 'd' || l[6] != ' ' || l[10] != 'e' || l[15] != 'y' || l[16] != 0) return 1;
    l = line (&w, 0);
    if (l[0] != 'f' || l[4] != 't' || l[5] != 0) return 2;
    if (rest (&w, 6) != 10 + 's' + 'e' + 'c' + 'o' + 'n' + 'd') return 3;
    if (rest (&w, 13) != 5 + 'l' + 'i' + 'n' + 'e') return 4;
    if (*skip (&w, 17) != 'x' || skip (&w, 0) != text) return 5;
    return 42;
}
