/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step G (oocc#188): the root class, NSObject, and the protocol of
** the same name, by OpenStep's names (the owner's word, oocc#188), so that
** Objective-C written for them compiles unchanged; written for oocc from what
** those interfaces mean (libsrc/objc/NSObject.m). An object counts its
** owners: +alloc and +new give an object one, -retain adds one, -release
** takes one away and frees the object (-dealloc) when the last is gone, and
** -autorelease hands one to the innermost NSAutoreleasePool, which releases
** it when the pool is drained. An object holds at most 65,535 owners: a
** -retain past that writes "objc: too many owners of a CLASS" to stderr and
** calls abort(). One thread: the counts and the pools aren't
** locked. A class is an object too, never freed: its -retain and -release do
** nothing. oocc#189: -description is an NSString (<Foundation/NSString.h>), an
** object's its class's name, a class's (+description) its own name, with no
** address, so that it is the same in every run.
*/

#ifndef _FOUNDATION_NSOBJECT_H
#define _FOUNDATION_NSOBJECT_H

#ifndef __OBJC__
#error "<Foundation/NSObject.h> is Objective-C's: build the file as Objective-C (.m, or --objc)"
#endif

#include <objc/objc.h>

/* OpenStep's integers, as wide as int */
typedef int NSInteger;
typedef unsigned NSUInteger;

/* oocc#189: how two objects are ordered, as -compare: gives it */
typedef enum {
    NSOrderedAscending = -1,
    NSOrderedSame = 0,
    NSOrderedDescending = 1
} NSComparisonResult;

@class NSString;

/* What every object answers, NSObject's own or another root's */
@protocol NSObject
- (BOOL) isEqual: (id) object;          /* the same object, unless a class says otherwise */
- (NSUInteger) hash;                    /* the same for two objects isEqual: calls equal */
- (Class) class;
- (Class) superclass;
- (BOOL) isKindOfClass: (Class) aClass;         /* of aClass or a subclass of it */
- (BOOL) isMemberOfClass: (Class) aClass;       /* of aClass itself */
- (BOOL) respondsToSelector: (SEL) aSelector;
- (BOOL) conformsToProtocol: (const struct objc_protocol __far *) aProtocol;  /* its class's or a superclass's */
- (id) performSelector: (SEL) aSelector;                        /* a method taking no argument, its result an id */
- (id) performSelector: (SEL) aSelector withObject: (id) object;        /* one taking one id */
- (id) retain;
- (void) release;
- (id) autorelease;
- (NSUInteger) retainCount;
- (NSString *) description;             /* oocc#189: its class's name, autoreleased */
@end

@interface NSObject <NSObject>
{
    NSUInteger __retainCount;           /* its owners but one: oocc's, not OpenStep's; a subclass doesn't use it */
}
+ (void) initialize;
+ (instancetype) alloc;                 /* a new object, its instance variables 0, one owner; nil if the heap is full */
+ (instancetype) new;                   /* [[self alloc] init] */
+ (Class) class;                        /* the class itself */
+ (Class) superclass;
+ (BOOL) conformsToProtocol: (const struct objc_protocol __far *) aProtocol;
+ (id) retain;                          /* a class is never freed: these do nothing */
+ (void) release;
+ (id) autorelease;
+ (NSUInteger) retainCount;             /* the most a count holds */
+ (NSString *) description;             /* oocc#189: the class's name, autoreleased */
- (instancetype) init;
- (void) dealloc;                       /* frees the object; a subclass's frees its own, then sends [super dealloc] */
- (void) doesNotRecognizeSelector: (SEL) aSelector;     /* says which and stops the program: never returns */
@end

#endif
