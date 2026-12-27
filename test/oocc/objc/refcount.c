/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: refcount.m's twin for the host's build: Tracked's -dealloc as a C function by the name the front end
** gives it, its records as C data (host.c's tables list them), and its checks, each send a call through
** objc_msg_lookup (ns.h's SEND), the super send a call of NSObject's function (foundation.c's). */

#include <limits.h>
#include "objctest.h"
#include "ns.h"

void _i_NSObject_dealloc (id self, SEL _cmd);

int tracked_deallocs;

void _i_Tracked_dealloc (id self, SEL _cmd)
{
    ++tracked_deallocs;
    _i_NSObject_dealloc (self, _cmd);
}

extern const struct objc_class NSObjectMeta, NSObject, TrackedMeta, Tracked;
static struct objc_class_state trackedstate = { 0, &Tracked, 0 };
static const struct objc_method trackedim[] = { { SEL_dealloc, (IMP) _i_Tracked_dealloc } };
struct tracked_layout {
    Class isa;
    unsigned retainCount;
};
const struct objc_class TrackedMeta = { &NSObjectMeta, &NSObjectMeta, "Tracked", 0, 0, 0, &trackedstate, 0, 0 };
const struct objc_class Tracked = {
    &TrackedMeta, &NSObject, "Tracked", trackedim, 1, sizeof (struct tracked_layout), &trackedstate, 0, 0
};

void refcount (void)
{
    Class T = &Tracked;
    long h = heap_free ();
    id t = SEND (id, T, new);

    SEND (id, t, retain);
    SEND (id, t, retain);
    check (133, SEND (unsigned, t, retainCount), 3);
    SEND (void, t, release);
    SEND (void, t, release);
    check (134, SEND (unsigned, t, retainCount) * 10 + tracked_deallocs, 10);
    SEND (void, t, release);
    check (135, tracked_deallocs, 1);
    check (136, heap_free () == h, 1);
    check (137, SEND (id, T, retain) == (id) T && SEND (unsigned, T, retainCount) == UINT_MAX, 1);
    SEND (void, T, release);
    check (138, SEND1 (BOOL, T, respondsToSelector_C, SEL, SEL_new), 1);
}
