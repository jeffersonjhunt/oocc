/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: main.c's test, NSAutoreleasePool (libsrc/objc/NSAutoreleasePool.m), on refcount.m's Tracked, whose
** -dealloc counts itself: an object autoreleased lives until its pool is drained, and is freed then; one retained
** before it was autoreleased outlives the drain, its count back to one; draining an inner pool releases only its
** own objects; releasing an outer pool with an inner one still open drains both; a pool holding more objects than
** one of its blocks (30) releases them all; an object autoreleased twice is released twice; and the heap is back
** where it was once every pool is gone, the pools' blocks freed with them. pool.c is its twin for the host's
** build. */

#include "objctest.h"
#import "ns.h"

void pool (void)
{
    long h = heap_free ();
    int d = tracked_deallocs, i;
    NSAutoreleasePool *p = [[NSAutoreleasePool alloc] init], *outer, *inner;
    Tracked *a = [[Tracked new] autorelease], *b = [[[Tracked new] retain] autorelease];

    check (139, (tracked_deallocs - d) * 10 + [a retainCount], 1);            /* not yet released */
    [p drain];
    check (140, (tracked_deallocs - d) * 10 + [b retainCount], 11);           /* a freed; b back to one owner */
    [b release];

    d = tracked_deallocs;
    outer = [[NSAutoreleasePool alloc] init];
    [[Tracked new] autorelease];
    inner = [[NSAutoreleasePool alloc] init];
    [[Tracked new] autorelease];
    [inner drain];
    check (141, tracked_deallocs - d, 1);                                       /* the inner pool's object only */
    inner = [[NSAutoreleasePool alloc] init];
    [[Tracked new] autorelease];
    [outer release];
    check (142, tracked_deallocs - d, 3);                                       /* the inner one's, and the outer's */

    d = tracked_deallocs;
    p = [[NSAutoreleasePool alloc] init];
    for (i = 0; i < 100; ++i) {
        [[Tracked new] autorelease];
    }
    a = [[Tracked new] retain];
    [a autorelease];
    [a autorelease];
    [p drain];
    check (143, tracked_deallocs - d, 101);                                     /* past a block; a twice */
    check (144, heap_free () == h, 1);
}
