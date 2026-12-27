/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#248: main.c's test of @autoreleasepool blocks, on refcount.m's Tracked, whose -dealloc counts itself: each
** way out of a block drains its pool, so the object autoreleased in it is freed and the pools open are the ones open
** before (depth (), against the depth before): falling off its end, return, return with a value (made before the
** drain, so an object retained then autoreleased in the block outlives it with one owner), break out of a loop,
** continue, goto out of it (forward, and back), and nested blocks, the inner drained first, by its end, a return
** out of both and gotos out of one and of two. arpool.c is its twin for the host's build, each drain written out. */

#include "objctest.h"
#import "ns.h"

/* A pool as NSAutoreleasePool lays it out: NSObject's, then the pool it is inside */
struct pool_view {
    Class isa;
    unsigned owners;
    struct pool_view __far *outer;
};

static int d;                           /* tracked_deallocs at a case's start */
static Tracked *made;                   /* retval ()'s object */

/* The pools open, by a new one's chain */
static int depth (void)
{
    NSAutoreleasePool *p = [[NSAutoreleasePool alloc] init];
    const struct pool_view __far *v = (const struct pool_view __far *) p;
    int n = 0;

    while ((v = v->outer) != 0) {
        ++n;
    }
    [p drain];
    return n;
}

static void falloff (void)
{
    @autoreleasepool {
        [[Tracked new] autorelease];
    }
}

static void ret (void)
{
    @autoreleasepool {
        [[Tracked new] autorelease];
        return;
    }
}

static Tracked *retval (void)
{
    @autoreleasepool {
        Tracked *t = [Tracked new];

        [[t retain] autorelease];
        made = t;
        return t;
    }
}

static int brk (void)
{
    int i;

    for (i = 0; i < 5; ++i) {
        @autoreleasepool {
            [[Tracked new] autorelease];
            if (i == 2) {
                break;
            }
        }
    }
    return i;
}

static int cont (void)
{
    int i, n = 0;

    for (i = 0; i < 4; ++i) {
        @autoreleasepool {
            [[Tracked new] autorelease];
            if (i & 1) {
                continue;
            }
            ++n;
        }
    }
    return n;
}

static int gofwd (int i)
{
    @autoreleasepool {
        [[Tracked new] autorelease];
        if (i == 0) {
            goto out;
        }
        i = 99;
    }
out:
    return i;
}

static int goback (void)
{
    int i = 0;

again:
    if (i < 3) {
        @autoreleasepool {
            [[Tracked new] autorelease];
            ++i;
            goto again;
        }
    }
    return i;
}

static int nested (void)
{
    int inner;

    @autoreleasepool {
        [[Tracked new] autorelease];
        @autoreleasepool {
            [[Tracked new] autorelease];
        }
        inner = tracked_deallocs - d;
    }
    return inner;
}

static void nestret (void)
{
    @autoreleasepool {
        [[Tracked new] autorelease];
        @autoreleasepool {
            [[Tracked new] autorelease];
            return;
        }
    }
}

static int nestgoto (void)
{
    int mid = -1;

    @autoreleasepool {
        [[Tracked new] autorelease];
        @autoreleasepool {
            [[Tracked new] autorelease];
            goto inner;
        }
    inner:
        mid = tracked_deallocs - d;
        @autoreleasepool {
            [[Tracked new] autorelease];
            goto out;
        }
    }
out:
    return mid;
}

void arpool (void)
{
    long h = heap_free ();
    int D = depth (), n;
    Tracked *t;

    d = tracked_deallocs;
    falloff ();
    check (146, (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    ret ();
    check (147, (tracked_deallocs - d) * 10 + depth () - D, 10);
    d = tracked_deallocs;
    t = retval ();
    check (148, (tracked_deallocs - d) * 10 + depth () - D, 0);
    check (149, (t == made) * 10 + [t retainCount], 11);                        /* the pool's owner released */
    [t release];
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
    check (155, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 120);  /* the inner first */
    d = tracked_deallocs;
    nestret ();
    check (156, (tracked_deallocs - d) * 10 + depth () - D, 20);
    d = tracked_deallocs;
    n = nestgoto ();
    check (157, n * 100 + (tracked_deallocs - d) * 10 + depth () - D, 130);  /* the inner, then both */
    check (158, heap_free () == h, 1);
}
