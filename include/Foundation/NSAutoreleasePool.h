/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step G (oocc#188): NSAutoreleasePool, by OpenStep's name
** (libsrc/objc/NSAutoreleasePool.m). The pools are a stack: a new one is the
** innermost, and an object's -autorelease (or +addObject:) puts it in that
** one, once for each time. Draining a pool (-drain, or -release) drains the
** pools inside it first, then releases each object it holds, once for each
** time it was put there, the latest first, then frees the pool: a pool is
** never retained, and is drained once (after that it is freed memory).
** With no pool, an object autoreleased is said on stderr and never released.
*/

#ifndef _FOUNDATION_NSAUTORELEASEPOOL_H
#define _FOUNDATION_NSAUTORELEASEPOOL_H

#include <Foundation/NSObject.h>

@interface NSAutoreleasePool : NSObject
{
    NSAutoreleasePool *__outer;         /* oocc's: the pool it is inside */
    void *__blocks;                     /* oocc's: the objects it holds */
}
+ (void) addObject: (id) object;        /* into the innermost pool */
- (void) addObject: (id) object;
- (void) drain;
@end

#endif
