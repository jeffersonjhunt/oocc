/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step G (oocc#188): NSObject, the root class (<Foundation/NSObject.h>),
** on the runtime's object API. An object's owners but one are its
** __retainCount, so the zeroed object class_createInstance makes has one.
** Since oocc#188 a root's metaclass's superclass is the root, so a class
** answers these instance methods too, self the class: those that would
** count or free an object have class methods of their own, which do nothing.
** oocc#189: -description and +description, the class's name as an NSString,
** NSString.m's __objc_name_string.
*/

#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <Foundation/NSAutoreleasePool.h>
#include <Foundation/NSString.h>

NSString* __objc_name_string (Class cls);      /* NSString.m's */



static void say (const char* a, const char __far* b, const char* c, const char __far* d)
/* Write a, b, c and d (two far strings, b and d, if not 0) and a newline to
** stderr
*/
{
    fputs (a, stderr);
    if (b != 0) {
        while (*b != '\0') {
            fputc (*b++, stderr);
        }
    }
    fputs (c, stderr);
    if (d != 0) {
        while (*d != '\0') {
            fputc (*d++, stderr);
        }
    }
    fputc ('\n', stderr);
}



static BOOL adopts (Class cls, const struct objc_protocol __far* p)
/* YES if cls, or a superclass of it, or a category of one, adopts p */
{
    for (; cls != Nil; cls = class_getSuperclass (cls)) {
        if (class_conformsToProtocol (cls, p)) {
            return YES;
        }
    }
    return NO;
}



@implementation NSObject

+ (void) initialize
{
}

+ (id) alloc
{
    return class_createInstance (self, 0);
}

+ (id) new
{
    return [[self alloc] init];
}

+ (Class) class
{
    return self;
}

+ (Class) superclass
{
    return class_getSuperclass (self);
}

+ (BOOL) conformsToProtocol: (const struct objc_protocol __far *) aProtocol
{
    return adopts (self, aProtocol);
}

+ (id) retain
{
    return self;
}

+ (void) release
{
}

+ (id) autorelease
{
    return self;
}

+ (NSUInteger) retainCount
{
    return UINT_MAX;
}

+ (NSString *) description
{
    return __objc_name_string (self);
}

- (id) init
{
    return self;
}

- (void) dealloc
{
    object_dispose (self);
}

- (id) retain
{
    if (__retainCount == UINT_MAX - 1) {
        say ("objc: too many owners of a ", class_getName (object_getClass (self)), "", 0);
        abort ();
    }
    ++__retainCount;
    return self;
}

- (void) release
{
    if (__retainCount == 0) {
        [self dealloc];
    } else {
        --__retainCount;
    }
}

- (id) autorelease
{
    [NSAutoreleasePool addObject: self];
    return self;
}

- (NSUInteger) retainCount
{
    return __retainCount + 1;
}

- (NSString *) description
{
    return __objc_name_string (object_getClass (self));
}

- (Class) class
{
    return object_getClass (self);
}

- (Class) superclass
{
    return class_getSuperclass (object_getClass (self));
}

- (BOOL) isKindOfClass: (Class) aClass
{
    Class c;
    for (c = object_getClass (self); c != Nil; c = class_getSuperclass (c)) {
        if (c == aClass) {
            return YES;
        }
    }
    return NO;
}

- (BOOL) isMemberOfClass: (Class) aClass
{
    return object_getClass (self) == aClass;
}

- (BOOL) respondsToSelector: (SEL) aSelector
{
    return class_respondsToSelector (object_getClass (self), aSelector);
}

- (BOOL) conformsToProtocol: (const struct objc_protocol __far *) aProtocol
{
    return adopts (object_getClass (self), aProtocol);
}

- (id) performSelector: (SEL) aSelector
{
    return ((id (*) (id, SEL)) objc_msg_lookup (self, aSelector)) (self, aSelector);
}

- (id) performSelector: (SEL) aSelector withObject: (id) object
{
    return ((id (*) (id, SEL, id)) objc_msg_lookup (self, aSelector)) (self, aSelector, object);
}

- (BOOL) isEqual: (id) object
{
    return self == object;
}

- (NSUInteger) hash
{
    unsigned long a = (unsigned long) self;
    return (NSUInteger) a ^ (NSUInteger) (a >> 16);
}

- (void) doesNotRecognizeSelector: (SEL) aSelector
{
    say ("objc: ", class_getName (object_getClass (self)), " doesn't respond to ", sel_getName (aSelector));
    abort ();
}

@end
