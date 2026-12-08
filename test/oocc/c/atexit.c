/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): returning from main is exit() with its value (crt0.s): the functions given to atexit() run, last
** registered first, and _Exit() ends the program at once with its own status. main returns 3; the last handler
** to run exits 42, which it reaches only if the other ran first. expect: 42 */
#include <stdlib.h>

static int order;

static void first(void)
{
    /* registered first, so run last */
    _Exit(order == 1 ? 42 : 1);
}

static void second(void)
{
    order = 1;
}

int main(void)
{
    if (atexit(first) != 0) return 2;
    if (atexit(second) != 0) return 2;
    return 3;
}
