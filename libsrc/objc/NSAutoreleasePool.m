/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step G (oocc#188): NSAutoreleasePool (<Foundation/NSAutoreleasePool.h>).
** The innermost pool is Inner, each pool's __outer the one it is inside. A
** pool holds its objects in blocks from the heap, a list, the newest first,
** each of BLOCK objects; draining releases them the latest first, and an
** object a release autoreleases goes into the pool being drained (the
** innermost by then), which is drained until it holds none. Every block is
** freed with its pool, so a pool drained leaves the heap as it found it.
** oocc#248: __objc_pool_push and __objc_pool_pop are the front end's, for
** @autoreleasepool (spec/abi-65816.md section 14).
*/

#include <stdio.h>
#include <stdlib.h>
#include <Foundation/NSAutoreleasePool.h>

#define BLOCK   30

struct block {
    struct block*       next;           /* the one filled before it */
    unsigned            count;
    id                  objects[BLOCK];
};

static NSAutoreleasePool* Inner;



@implementation NSAutoreleasePool

+ (void) addObject: (id) object
{
    const char __far* n;
    if (Inner != nil) {
        [Inner addObject: object];
        return;
    }
    fputs ("objc: no pool: a ", stderr);
    for (n = class_getName (object_getClass (object)); *n != '\0'; ++n) {
        fputc (*n, stderr);
    }
    fputs (" autoreleased with none is never released\n", stderr);
}

- (id) init
{
    __outer = Inner;
    Inner = self;
    return self;
}

- (void) addObject: (id) object
{
    struct block* b = __blocks;
    if (b == 0 || b->count == BLOCK) {
        if ((b = malloc (sizeof (struct block))) == 0) {
            fputs ("objc: no memory for an autorelease pool\n", stderr);
            abort ();
        }
        b->next = __blocks;
        b->count = 0;
        __blocks = b;
    }
    b->objects[b->count++] = object;
}

- (void) drain
{
    [self release];
}

- (void) release
{
    NSAutoreleasePool* p;
    struct block*      b;
    id                 o;

    /* Not in the stack: a pool +alloc'd and never -init'd, which does
    ** nothing and leaks (a pool drained already is freed: a second drain
    ** is a send to freed memory, which never safely gets here)
    */
    for (p = Inner; p != nil && p != self; p = p->__outer) {
    }
    if (p == nil) {
        return;
    }

    /* The pools inside it, then its objects, the latest first */
    while (Inner != self) {
        [Inner release];
    }
    while ((b = __blocks) != 0) {
        if (b->count == 0) {
            __blocks = b->next;
            free (b);
        } else {
            o = b->objects[--b->count];
            [o release];
        }
    }
    Inner = __outer;
    [self dealloc];
}

- (id) retain
{
    return self;                        /* a pool has one owner, whoever drains it */
}

- (id) autorelease
{
    return self;
}

@end



/* oocc#248: an @autoreleasepool block's entry, a new pool, the innermost;
** R252-2: with the heap full, said, and abort(), as -addObject: does
*/
id __objc_pool_push (void)
{
    id p = [[NSAutoreleasePool alloc] init];

    if (p == nil) {
        fputs ("objc: no memory for an autorelease pool\n", stderr);
        abort ();
    }
    return p;
}



/* oocc#248: a way out of the block: its pool drained, the ones inside it
** first; nothing if it is no longer in the stack (drained already, by a
** pool it is inside drained from inside the block: undefined, the guide)
*/
void __objc_pool_pop (id pool)
{
    NSAutoreleasePool* p;

    for (p = Inner; p != nil && p != pool; p = p->__outer) {
    }
    if (p != nil) {
        [p drain];
    }
}
