/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: the classes of main.c's checks of NSObject and NSAutoreleasePool (<Foundation/Foundation.h>,
** libsrc/objc/NSObject.m and NSAutoreleasePool.m), declared for nsobject.m and refcount.m, which implement them, and
** pool.m. Vehicle, NSObject's subclass adopting Movable, its -init setting made; Car, Vehicle's, its -init setting
** doors after [super init]; Racer, Car's, with no methods of its own; Wheels, a category of Vehicle; and Tracked,
** NSObject's subclass whose -dealloc counts itself, then sends [super dealloc]. For the host's build, the same
** checks' C: nsobject.c, refcount.c and pool.c, on foundation.c's twin of the two classes. */

#ifndef NS_H
#define NS_H

#ifdef __OBJC__
#import <Foundation/Foundation.h>

@protocol Movable
- (int) made;
@end

@interface Vehicle : NSObject <Movable>
{
    int made;
}
- (id) me;
- (id) echo: (id) o;
@end

@interface Vehicle (Wheels)
- (int) wheels;
@end

@interface Car : Vehicle
{
    int doors;
}
- (int) doors;
@end

@interface Racer : Car
@end

@interface Tracked : NSObject
@end

NSString *other_literal (void);         /* oocc#267: nsobject.m's literal, for strings.m's objc/literal_modules */
#else
/* The host's sends: through objc_msg_lookup, by the method's type T (and its argument's, AT); r evaluated twice */
#define SEND(T, r, s)           (((T (*) (id, SEL)) objc_msg_lookup ((id) (r), SEL_##s)) ((id) (r), SEL_##s))
#define SEND1(T, r, s, AT, a)   (((T (*) (id, SEL, AT)) objc_msg_lookup ((id) (r), SEL_##s)) ((id) (r), SEL_##s, a))
#endif

extern int tracked_deallocs;            /* Tracked's -dealloc's */

/* The heap's free bytes (oocc's _heapmemavail); the host's build: less than 0, the blocks foundation.c holds */
long heap_free (void);

/* The checks, after proto.m's: nsobject.m's of NSObject's methods, refcount.m's of the counts, pool.m's of the pools */
void nsobject (void);
void refcount (void);
void pool (void);
void arpool (void);                     /* oocc#248: arpool.m's of @autoreleasepool blocks */
void strings (void);                    /* oocc#189: strings.m's of NSString and @"..." */

#endif
