/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): setjmp() and longjmp() (libsrc/native816/setjmp.s): the value setjmp returns the second time (1
** for a longjmp of 0), a jump out of nested calls with the stack put back, and D put back after a jump from code
** running with D elsewhere (anyd.c's oocc_call_with_d). expect: 42 */
#include <setjmp.h>

int oocc_call_with_d(unsigned d, int (*f)(int), int arg);
unsigned oocc_get_d(void);

static jmp_buf env;
static int depth;

static void down(int n)
{
    ++depth;
    if (n == 0) {
        longjmp(env, 7);
    }
    down(n - 1);
    depth = -100;               /* never: the jump passes over it */
}

static int jump_with_d(int v)
{
    longjmp(env, v);
    return 0;
}

static int add(int a, int b) { return a + b; }

int main(void)
{
    static int r;               /* static: kept across the jump without volatile */
    unsigned d = oocc_get_d();

    r = setjmp(env);
    if (r == 0) {
        longjmp(env, 5);
    }
    if (r != 5) return 1;

    r = setjmp(env);
    if (r == 0) {
        longjmp(env, 0);
    }
    if (r != 1) return 2;       /* longjmp(env, 0) makes setjmp return 1 */

    depth = 0;
    r = setjmp(env);
    if (r == 0) {
        down(10);
    }
    if (r != 7 || depth != 11) return 3;

    r = setjmp(env);
    if (r == 0) {
        oocc_call_with_d(0xD000, jump_with_d, 9);
    }
    if (r != 9) return 4;
    if (oocc_get_d() != d) return 5;

    /* the stack is whole: calls and the return from main still work */
    return add(40, 2);
}
