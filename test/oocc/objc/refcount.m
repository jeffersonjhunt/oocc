/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: main.c's test, NSObject's counts of an object's owners (libsrc/objc/NSObject.m): Tracked, whose -dealloc
** counts itself and sends [super dealloc], made by +new with one owner, retained twice and released three times: its
** -retainCount follows, its -dealloc runs at the last release, not before and once, and NSObject's frees it, the heap
** back where it was; a class's -retain and -release do nothing, it being never freed. refcount.c is its twin for the
** host's build. */

#include <limits.h>
#include "objctest.h"
#import "ns.h"

int tracked_deallocs;

@implementation Tracked
- (void) dealloc
{
    ++tracked_deallocs;
    [super dealloc];
}
@end

void refcount (void)
{
    long h = heap_free ();
    Tracked *t = [Tracked new];

    [t retain];
    [t retain];
    check (133, [t retainCount], 3);
    [t release];
    [t release];
    check (134, [t retainCount] * 10 + tracked_deallocs, 10);                 /* one owner left: not freed */
    [t release];
    check (135, tracked_deallocs, 1);                                           /* the last: freed, once */
    check (136, heap_free () == h, 1);                                          /* by NSObject's -dealloc */
    check (137, [Tracked retain] == [Tracked class] && [Tracked retainCount] == UINT_MAX, 1);
    [Tracked release];
    check (138, [Tracked respondsToSelector: @selector (new)], 1);              /* the class is still there */
}
