/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 stage's step 3 (plans/r0-loop.md): longjmp past functions that keep values in r4-r7 (-O's
** PromoteSlots). A function that saved its caller's values there and is passed over by a longjmp never puts them
** back, so setjmp keeps r4-r7 in the jmp_buf and longjmp puts them back (libsrc/native816/setjmp.s).
** - 1, 2: top() keeps its count and total in r4-r7 and calls middle(), which calls setjmp; deep(), which keeps its
**   own there, jumps back to middle() from inside its loop. top()'s values must be as they were.
** - 3: a function calling setjmp is left as it is by the pass: its volatile local, changed in a loop after setjmp,
**   is as last stored after the jump (in r4-r7 it would be put back as at setjmp).
** Seen to fail with -O against a library and a pass broken in a scratch copy (plans/r0-loop.md, progress).
** expect: 42 */
#include <setjmp.h>

static jmp_buf env;

static int deep(int n)
{
    int i;
    int s = 0;
    for (i = 0; i < n; ++i) {
        s += i * 7;
        if (i == n - 1) {
            longjmp(env, s + 1);
        }
    }
    return s;
}

static int middle(int n)
{
    int r = setjmp(env);
    if (r == 0) {
        deep(n);
        return -1;
    }
    return r;
}

static long top(int n)
{
    long t = 0;
    int k;
    for (k = 1; k <= n; ++k) {
        t += middle(k + 3) * 10L + k;
    }
    return t;
}

static void jumper(void)
{
    longjmp(env, 1);
}

static int vol(int n)
{
    volatile int v = 0;
    int i;
    if (setjmp(env) == 0) {
        for (i = 0; i < n; ++i) {
            v += 3;
        }
        jumper();
    }
    return v;
}

int main(void)
{
    long want = 0;
    int k;
    /* middle(m) = 7 * (0 + 1 + ... + (m - 1)) + 1 */
    for (k = 1; k <= 6; ++k) {
        int m = k + 3;
        want += (7L * m * (m - 1) / 2 + 1) * 10L + k;
    }
    if (top(6) != want) return 1;
    if (top(1) != (7L * 4 * 3 / 2 + 1) * 10L + 1) return 2;
    if (vol(5) != 15) return 3;
    return 42;
}
