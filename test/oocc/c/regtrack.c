/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the r0 pointer stage (plans/r0-pointer.md, step 1): -O's RegTrack (src/cc65/codeopt816.c) removes a reload
** of a pointer into r0 (or Y), a load or a store of a value already where it goes, while nothing could have
** changed it. Each check here changes the pointer, or what holds it, between two accesses, so that a pass that
** didn't forget would read through the old pointer:
** - a pointer parameter whose address is taken, changed through that address (++*pp, by r1, r0 left holding
**   it) between two accesses;
** - a pointer changed by a call between two accesses;
** - a pointer reloaded after a label reached by two paths with different values (a loop's head, the pointer
**   changed in the body);
** - r0 overwritten by a far store (through another pointer) between two accesses;
** - two pointers in stack slots, the second's slot at the first's offset after a push between the two loads;
** - a local whose address is taken, saved, changed through its address, and given the saved value again (the
**   review's F2): the last store isn't redundant, though the pass saw the same value in the slot before; the
**   address from &v, and from a call.
** Each check returns its own number; all pass: 42.
** Seen to fail with -O against passes broken in a scratch copy (plans/r0-pointer.md, progress): stores through a
** pointer forgetting nothing (1, large model); calls forgetting nothing (2, large); labels forgetting nothing (3,
** both models); pushes and pulls not moving the slots' keys (6, both). The far store is guarded twice, as its
** STA [r0],Y forgets everything and its STA r0 renumbers r0: with stores through a pointer forgetting nothing and
** a pseudo-register's number kept at a store once it has one, it fails at 1, and at 4 with check 1 taken out
** (large). Checks 1, 2 and 4 fail only in the large model: in the small model the pointer in question is held in Y,
** which the store through a pointer or the call between changes anyway, so the reload stays whatever the broken
** pass knows. Against a store through a pointer (STA (1,s),y) forgetting nothing, the file fails at 7 in the small
** model and 1 in the large; checks 7 and 8 each fail alone (the checks before taken out) in both models, as the
** stack slot is what's stale.
** expect: 42 */

static unsigned char a1[8] = { 10, 11, 12, 13, 14, 15, 16, 17 };
static unsigned char a2[8] = { 20, 21, 22, 23, 24, 25, 26, 27 };

/* 1: through its own address */
static int byaddr(unsigned char *p)
{
    unsigned char **pp = &p;
    int a = p[1];
    ++*pp;
    ++*pp;
    return a + p[1];
}

/* 2: by a call */
static void step(unsigned char **pp) { *pp += 3; }
static int bycall(unsigned char *p)
{
    int a = p[0];
    step (&p);
    return a + p[0];
}

/* 3: a loop's head, reached from before the loop and from its end */
static int byloop(unsigned char *p, unsigned char *q)
{
    unsigned char *r = p;
    int s = r[1];
    int i = 0;
    do {
        s += r[0];
        r = q;
    } while (++i < 2);
    return s;
}

/* 4: a far store between */
static int byfarstore(unsigned char *p, unsigned char *q)
{
    int a = p[2];
    q[3] = 99;
    return a + p[2];
}

/* 5: a push between (k + y[1]'s k): y's slot is then where x's was */
static int bypush(unsigned char *x, unsigned char *y, int k)
{
    return x[1] + (k + y[1]);
}

/* 7, 8: a local's own slot changed through its address, then stored again from a copy */
static short *same(short *p) { return p; }
static short restore(short k)
{
    short v = k, t;
    short *pv = &v;
    t = v;
    *pv = 9;
    v = t;
    return *pv;
}
static short restorecall(short k)
{
    short v = k, t;
    short *pv = same (&v);
    t = v;
    *pv = 9;
    v = t;
    return *pv;
}

int main(void)
{
    if (byaddr (a1) != 11 + 13) return 1;
    if (bycall (a1) != 10 + 13) return 2;
    if (byloop (a1, a2) != 11 + 10 + 20) return 3;
    if (byfarstore (a1, a2) != 12 + 12 || a2[3] != 99) return 4;
    if (byfarstore (a1 + 1, a1) != 13 + 99) return 5;
    if (bypush (a1, a2, 5) != 11 + 5 + 21) return 6;
    if (restore (42) != 42) return 7;
    if (restorecall (42) != 42) return 8;
    return 42;
}
