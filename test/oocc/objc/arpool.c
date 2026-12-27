/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#248: arpool.m's twin for the host's build, its checks, each @autoreleasepool block a pool made on entry and
** drained, written out, on each way out of it, each send a call through objc_msg_lookup (ns.h's SEND), on
** foundation.c's NSAutoreleasePool and refcount.c's Tracked. */

#include "objctest.h"
#include "ns.h"

extern const struct objc_class NSAutoreleasePool, Tracked;

/* A pool as foundation.c lays it out: NSObject's, then the pool it is inside */
struct pool_view {
    Class isa;
    unsigned owners;
    struct pool_view *outer;
};

struct trio {
    int a, b, c;
};

static int d;                           /* tracked_deallocs at a case's start */
static id made;                         /* retval ()'s object */

static id push (void)
{
    id p = SEND (id, &NSAutoreleasePool, alloc);

    return SEND (id, p, init);
}

static void pop (id p)
{
    SEND (void, p, drain);
}

static void autoreleased (void)
{
    id t = SEND (id, &Tracked, new);

    SEND (id, t, autorelease);
}

static int depth (void)
{
    id p = push ();
    const struct pool_view *v = (const struct pool_view *) p;
    int n = 0;

    while ((v = v->outer) != 0) {
        ++n;
    }
    pop (p);
    return n;
}

static void falloff (void)
{
    id p = push ();

    autoreleased ();
    pop (p);
}

static void ret (void)
{
    id p = push ();

    autoreleased ();
    pop (p);
}

static id retval (void)
{
    id p = push (), t = SEND (id, &Tracked, new);

    SEND (id, t, retain);
    SEND (id, t, autorelease);
    made = t;
    pop (p);
    return t;
}

static int brk (void)
{
    int i;

    for (i = 0; i < 5; ++i) {
        id p = push ();
        autoreleased ();
        if (i == 2) {
            pop (p);
            break;
        }
        pop (p);
    }
    return i;
}

static int cont (void)
{
    int i, n = 0;

    for (i = 0; i < 4; ++i) {
        id p = push ();
        autoreleased ();
        if (i & 1) {
            pop (p);
            continue;
        }
        ++n;
        pop (p);
    }
    return n;
}

static int gofwd (int i)
{
    id p = push ();

    autoreleased ();
    if (i == 0) {
        pop (p);
        goto out;
    }
    i = 99;
    pop (p);
out:
    return i;
}

static int goback (void)
{
    int i = 0;

again:
    if (i < 3) {
        id p = push ();
        autoreleased ();
        ++i;
        pop (p);
        goto again;
    }
    return i;
}

static int nested (void)
{
    int inner;
    id p = push (), q;

    autoreleased ();
    q = push ();
    autoreleased ();
    pop (q);
    inner = tracked_deallocs - d;
    pop (p);
    return inner;
}

static void nestret (void)
{
    id p = push (), q;

    autoreleased ();
    q = push ();
    autoreleased ();
    pop (p);                            /* the outer: the inner first */
    (void) q;
}

static int nestgoto (void)
{
    int mid = -1;
    id p = push (), q;

    autoreleased ();
    q = push ();
    autoreleased ();
    pop (q);
    mid = tracked_deallocs - d;
    q = push ();
    autoreleased ();
    pop (p);
    return mid;
}

static long retlong (void)
{
    id p = push ();

    autoreleased ();
    pop (p);
    return 0x12345678L;
}

static char retchar (void)
{
    id p = push ();

    autoreleased ();
    pop (p);
    return 'q';
}

static struct trio retstruct (void)
{
    id p = push ();
    struct trio t;

    autoreleased ();
    t.a = 1;
    t.b = 2;
    t.c = 3;
    pop (p);
    return t;
}

static long long retll (void)
{
    id p = push ();

    autoreleased ();
    pop (p);
    return 0x123456789ABCDEF0LL;
}

static int swleave (int k)
{
    int n = 0;

    switch (k) {
        case 1: {
            id p = push ();
            autoreleased ();
            n = 1;
            pop (p);
            break;
        }
        default:
            n = 2;
    }
    return n;
}

static int swinside (int k)
{
    int mid = -1;
    id p = push ();

    autoreleased ();
    switch (k) {
        case 1:
            break;
        default:
            mid = 99;
    }
    mid = tracked_deallocs - d;
    pop (p);
    return mid;
}

static int docont (void)
{
    int i = 0, n = 0;

    do {
        id p = push ();
        autoreleased ();
        ++i;
        if (i & 1) {
            pop (p);
            continue;
        }
        ++n;
        pop (p);
    } while (i < 4);
    return n;
}

static int gowithin (int k)
{
    int mid = -1;
    id p = push ();

    autoreleased ();
    if (k == 0) {
        goto here;
    }
    mid = 99;
here:
    mid = tracked_deallocs - d;
    pop (p);
    return mid;
}

void arpool (void)
{
    long h = heap_free ();
    int D = depth (), n;
    id t;
    struct trio s;

    d = tracked_deallocs;
    falloff ();
    check (146, (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    ret ();
    check (147, (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    t = retval ();
    check (148, (tracked_deallocs - d) * 10 + depth () - D, 0);
    check (149, (t == made) * 10 + (int) SEND (unsigned, t, retainCount), 11);
    SEND (void, t, release);
    check (150, tracked_deallocs - d, 1);
    d = tracked_deallocs;
    n = brk ();
    check (151, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 230);
    d = tracked_deallocs;
    n = cont ();
    check (152, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 240);
    d = tracked_deallocs;
    n = gofwd (0);
    check (153, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    n = goback ();
    check (154, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 330);
    d = tracked_deallocs;
    n = nested ();
    check (155, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 120);
    d = tracked_deallocs;
    nestret ();
    check (156, (tracked_deallocs - d) * 10 + depth () - D, 20);
    d = tracked_deallocs;
    n = nestgoto ();
    check (157, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 130);
    check (158, heap_free () == h, 1);
    d = tracked_deallocs;
    n = retlong () == 0x12345678L;
    check (159, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 110);
    d = tracked_deallocs;
    n = retchar () == 'q';
    check (160, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 110);
    d = tracked_deallocs;
    s = retstruct ();
    check (161, (s.a * 100 + s.b * 10 + s.c) * 100 + (tracked_deallocs - d) * 10 + depth () - D, 12310);
    d = tracked_deallocs;
    n = retll () == 0x123456789ABCDEF0LL;
    check (162, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 110);
    d = tracked_deallocs;
    n = swleave (1);
    check (163, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 110);
    d = tracked_deallocs;
    n = swinside (1);
    check (164, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    n = docont ();
    check (165, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 240);
    d = tracked_deallocs;
    n = gowithin (0);
    check (166, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 10);
    check (167, heap_free () == h, 1);
}
