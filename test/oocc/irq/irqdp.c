/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 stage's step 3 (plans/r0-loop.md): an interrupt handler whose callee keeps values in r4-r7 (-O's
** PromoteSlots), interrupting code that keeps its own there, under run816 --irq (test/oocc/irq/run.sh), with three
** stubs (stub.s).
** - chk() keeps its total, pointer and counts in r4-r7 and uses r0-r3 throughout (the long multiply's operand and
**   its helper's work, the indexed load's address in the large model); every 64 bytes it calls mix(), which keeps
**   its own values in r4-r7, so it must save chk()'s and put them back.
** - handler() calls mix() too, from the interrupt.
** main() runs chk() with interrupts off for the reference, which must be the host's (E4321EEB: the same C, 32-bit
** unsigned, built by gcc), then on: the two must agree, and interrupts must have come (at least 10). Exit 42, else
** 1 (the totals differ), 2 (too few interrupts), 3 (the handler's own sums disagreed) or 4 (the reference isn't
** the host's: chk()'s values lost across its call to mix(), without any interrupt).
** What each stub guards (review F2):
** - its own direct page (spec 8's stub): passes. A handler's r0-r7 are its own, not the interrupted code's.
** - SHARED_D, on the interrupted code's page, r0-r3 not kept: fails, the scratch lost (run.sh doesn't run it).
** - SHARED_D and SAVE_R03, r0-r3 kept by the stub and r4-r7 not: passes only if the handler and its callees put
**   back every r4-r7 they change (spec 5), mix() as PromoteSlots makes it. Seen to fail (1, both models) with a
**   handler that changes r7 and doesn't put it back, which the first stub passes.
** Seen to fail with -O against a pass broken in a scratch copy (plans/r0-loop.md, progress). */

void irq_on (void);
void irq_off (void);

static volatile unsigned irqs;
static volatile unsigned bad;
static unsigned char buf[256];

/* a promoted loop: a long, a pointer and a count in r4-r7, the long shifts through r1 */
static unsigned long mix (unsigned long a, const unsigned char *p, unsigned n)
{
    while (n--) {
        a = (a << 3) ^ (a >> 5) ^ *p++;
    }
    return a;
}

/* the C handler, from stub.s: mix() twice over the same bytes must agree */
void handler (void)
{
    unsigned long x = mix (0x9E3779B9UL ^ irqs, buf + (irqs & 63), 32);
    unsigned long y = mix (0x9E3779B9UL ^ irqs, buf + (irqs & 63), 32);
    if (x != y) {
        ++bad;
    }
    ++irqs;
}

static unsigned long chk (const unsigned char *p, unsigned n, unsigned passes)
{
    unsigned long acc = 1;
    unsigned i, k;
    for (k = 0; k < passes; ++k) {
        for (i = 0; i < n; ++i) {
            acc = acc * 31 + p[i];
            if ((i & 63) == 63) {
                acc ^= mix (acc, p + i - 63, 16);
            }
        }
    }
    return acc;
}

int main (void)
{
    unsigned long ref, got;
    unsigned i;
    for (i = 0; i < 256; ++i) {
        buf[i] = (unsigned char) (i * 7 + 3);
    }
    irq_off ();
    ref = chk (buf, 256, 30);
    if (ref != 0xE4321EEBUL) return 4;
    irqs = 0;
    irq_on ();
    got = chk (buf, 256, 30);
    irq_off ();
    if (got != ref) return 1;
    if (irqs < 10) return 2;
    if (bad) return 3;
    return 42;
}
