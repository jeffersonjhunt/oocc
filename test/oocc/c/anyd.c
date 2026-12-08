/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(d)'s done condition: calls through a pointer work with any D (S1's JMP [abs] lesson; spec section 7).
** via() calls through a pointer, so it uses r0 through D; crt0's test entry oocc_call_with_d runs it with D moved
** to two other places (one not page-aligned), through __callr0 itself, and via() records the D it ran with.
** Each check returns its own number; all pass: 42. expect: 42 */
int oocc_call_with_d(unsigned d, int (*f)(int), int arg);
unsigned oocc_get_d(void);

static int twice(int x) { return x * 2; }
static int (*target)(int) = twice;
static unsigned seen_d;

static int via(int x)
{
    seen_d = oocc_get_d();
    return target(x) + 1;
}

int main(void)
{
    unsigned d0 = oocc_get_d();
    if (via(20) != 41 || seen_d != d0) return 1;
    if (oocc_call_with_d(0xD000, via, 20) != 41) return 2;
    if (seen_d != 0xD000) return 3;
    if (oocc_call_with_d(0xD123, via, 5) != 11) return 4;
    if (seen_d != 0xD123) return 5;
    if (oocc_get_d() != d0) return 6;                   /* D put back */
    if (via(1) != 3 || seen_d != d0) return 7;          /* and C still right there */
    return 42;
}
