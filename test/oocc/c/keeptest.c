/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 4): -O's KeepTest (src/cc65/codeopt816.c) keeps a test
** across a deferred increment or decrement ("while (n--)", "if (*p++)") in Y (tay ... tya) instead of pushing and
** pulling P (php ... plp), the n,s operands between made one less. Counting loops on ints, unsigneds, longs and
** chars, tests of a pointer stepped and of what it reads, a comparison's result kept across a step, the stepped
** value used after the test, each with locals around it on the stack. Each check returns its own number; all
** pass: 42.
** Seen to fail with -O against a compiler broken in a scratch copy (plans/r0-pointer.md, progress): the n,s between
** left as they were (a crash, 255, in the small model; a hang, 254, in the large). Its other guards (N/Z set from
** A before the PHP; nothing between touching Y; A, Y and C dead after) aren't seen failing: in the compiler's own
** code a kept test is always set from A, no step between touches Y (none of the 150 PHP-PLP stretches in the
** suites' and the S1 trial's -O code does), and nothing reads A, Y or C after the branch.
** expect: 42 */

static int cnt(int n) { int s = 0; while (n--) s += 3; return s; }
static unsigned ucnt(unsigned n, unsigned k) { unsigned s = k; while (n--) s += n; return s; }
static long lcnt(long n) { long s = 0; while (n--) s += 2; return s; }
static int ccnt(unsigned char n) { int s = 0; while (n--) ++s; return s; }
static int after(int n) { int s = 0; while (n--) s += n; return s * 100 + n; }
static int strl(const char *p) { int n = 0; while (*p++) ++n; return n; }
static int ptest(const char *p, const char *q) { int n = 0; if (p++) n += 1; if (q++) n += 10; return n * 1000 + *p + *q; }
static int cmpstep(int a, int b) { int n = 0; while (a != b--) ++n; return n * 10 + b; }
static int down(int *v, int n) { int s = 0, i = 0; while (n--) { s += v[i]; ++i; } return s; }
struct ctr { int pad; int n; };
static int memb(struct ctr *c) { int s = 0; while (c->n--) ++s; return s; }

int main(void)
{
    static int v[5] = { 1, 2, 3, 4, 5 };
    static struct ctr k = { 9, 6 };
    if (cnt (0) != 0 || cnt (1) != 3 || cnt (7) != 21) return 1;
    if (ucnt (4, 100) != 106 || ucnt (0, 5) != 5) return 2;
    if (lcnt (0x10001L) != 0x20002L || lcnt (0) != 0) return 3;
    if (ccnt (200) != 200 || ccnt (0) != 0) return 4;
    if (after (3) != 3 * 100 - 1) return 5;
    if (strl ("") != 0 || strl ("hello") != 5) return 6;
    if (ptest ("ab", "x") != 11 * 1000 + 'b') return 7;
    if (cmpstep (2, 7) != 5 * 10 + 1) return 8;
    if (down (v, 5) != 15 || down (v, 0) != 0) return 9;
    if (memb (&k) != 6 || k.n != -1) return 10;
    return 42;
}
