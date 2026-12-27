/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: pool.m's twin for the host's build, its checks, each send a call through objc_msg_lookup (ns.h's SEND),
** on foundation.c's NSAutoreleasePool and refcount.c's Tracked. */

#include "objctest.h"
#include "ns.h"

extern const struct objc_class NSAutoreleasePool, Tracked;

static id newpool (void)
{
    id p = SEND (id, &NSAutoreleasePool, alloc);

    return SEND (id, p, init);
}

static id newtracked (void)
{
    id t = SEND (id, &Tracked, new);

    return t;
}

void pool (void)
{
    long h = heap_free ();
    int d = tracked_deallocs, i;
    id p = newpool (), outer, inner, a, b;

    a = newtracked ();
    a = SEND (id, a, autorelease);
    b = newtracked ();
    b = SEND (id, b, retain);
    b = SEND (id, b, autorelease);
    check (139, (tracked_deallocs - d) * 10 + (int) SEND (unsigned, a, retainCount), 1);
    SEND (void, p, drain);
    check (140, (tracked_deallocs - d) * 10 + (int) SEND (unsigned, b, retainCount), 11);
    SEND (void, b, release);

    d = tracked_deallocs;
    outer = newpool ();
    a = newtracked ();
    SEND (id, a, autorelease);
    inner = newpool ();
    a = newtracked ();
    SEND (id, a, autorelease);
    SEND (void, inner, drain);
    check (141, tracked_deallocs - d, 1);
    inner = newpool ();
    a = newtracked ();
    SEND (id, a, autorelease);
    SEND (void, outer, release);
    check (142, tracked_deallocs - d, 3);

    d = tracked_deallocs;
    p = newpool ();
    for (i = 0; i < 100; ++i) {
        a = newtracked ();
        SEND (id, a, autorelease);
    }
    a = newtracked ();
    SEND (id, a, retain);
    SEND (id, a, autorelease);
    SEND (id, a, autorelease);
    SEND (void, p, drain);
    check (143, tracked_deallocs - d, 101);
    check (144, heap_free () == h, 1);
}
