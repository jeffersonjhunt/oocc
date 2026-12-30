/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step H (oocc#189): NSString, NSMutableString and NSConstantString
** (<Foundation/NSString.h>). Every string is an NSString's instance: its
** __length and its __bytes, the bytes and a '\0' after them (0 for an empty
** string the library makes; @""'s a one-byte "\0"). A string NSString or
** NSMutableString makes holds its bytes from the heap and frees them with
** itself; an NSConstantString is @"...", the front end's record
** (spec/abi-65816.md section 14), its bytes in RODATA (DATA with
** --writable-strings), never freed. The methods are NSString's alone, on those two fields.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <Foundation/NSString.h>



static void past (NSUInteger index, NSUInteger length)
/* An index past a string's end: said, and abort() */
{
    fprintf (stderr, "objc: index %u past a string of %u\n", index, length);
    abort ();
}



static void nilstr (void)
/* R266-1: nil where a string is needed: said, and abort() */
{
    fputs ("objc: nil string\n", stderr);
    abort ();
}



static void nomem (void)
/* NSMutableString's heap full: said, and abort() */
{
    fputs ("objc: no memory for a string\n", stderr);
    abort ();
}



static NSString* made (const char* bytes, NSUInteger length)
/* A new NSString of length bytes from bytes, autoreleased; nil if the heap is full */
{
    NSString* s = [NSString alloc];
    char*     b;

    if (s == nil) {
        return nil;
    }
    if (length != 0) {
        if ((b = malloc (length + 1)) == 0) {
            [s release];
            return nil;
        }
        memcpy (b, bytes, length);
        b[length] = '\0';
        s->__bytes = b;
        s->__length = length;
    }
    return [s autorelease];
}



/* oocc#189: NSObject's -description and +description, its class's name
** (class_getName's, a far string), with no address (NSObject.m)
*/
NSString* __objc_name_string (Class cls)
{
    const char __far* n = class_getName (cls);
    NSUInteger        k;
    NSString*         s;

    for (k = 0; n[k] != '\0'; ++k) {
    }
    if ((s = made (0, 0)) == nil || k == 0) {
        return s;
    }
    if ((s->__bytes = malloc (k + 1)) == 0) {
        return nil;                     /* the pool releases the empty string */
    }
    s->__length = k;
    for (k = 0; n[k] != '\0'; ++k) {
        s->__bytes[k] = n[k];
    }
    s->__bytes[k] = '\0';
    return s;
}



@implementation NSString

+ (id) stringWithUTF8String: (const char *) bytes
{
    if (bytes == 0) {
        nilstr ();                      /* oocc#273: before +alloc, which is nil with the heap full */
    }
    return [[[self alloc] initWithUTF8String: bytes] autorelease];
}

- (id) initWithUTF8String: (const char *) bytes
{
    NSUInteger n;
    if (bytes == 0) {
        nilstr ();
    }
    n = strlen (bytes);
    if (n != 0) {
        if ((__bytes = malloc (n + 1)) == 0) {
            [self release];
            return nil;
        }
        memcpy (__bytes, bytes, n + 1);
        __length = n;
    }
    return self;
}

- (void) dealloc
{
    free (__bytes);
    [super dealloc];
}

- (NSUInteger) length
{
    return __length;
}

- (unichar) characterAtIndex: (NSUInteger) index
{
    if (index >= __length) {
        past (index, __length);
    }
    return (unsigned char) __bytes[index];
}

- (const char *) UTF8String
{
    return __bytes != 0? __bytes : "";
}

- (BOOL) isEqualToString: (NSString *) other
{
    if (other == nil) {
        return NO;
    }
    return other->__length == __length && (__length == 0 || memcmp (other->__bytes, __bytes, __length) == 0);
}

- (BOOL) isEqual: (id) object
{
    /* R266-5: object's class chain by the runtime's C calls, not a send of
    ** isKindOfClass:, which an object of another root class may not have:
    ** it gets NO, not an abort
    */
    Class c;
    Class str = [NSString class];
    if (object != nil) {
        for (c = object_getClass (object); c != Nil; c = class_getSuperclass (c)) {
            if (c == str) {
                return [self isEqualToString: object];
            }
        }
    }
    return NO;
}

- (NSUInteger) hash
{
    /* The bytes' hash: the same for two strings with the same bytes */
    NSUInteger h = 5381;
    NSUInteger i;
    for (i = 0; i < __length; ++i) {
        h = h * 33 + (unsigned char) __bytes[i];
    }
    return h;
}

- (NSComparisonResult) compare: (NSString *) other
{
    NSUInteger n;
    int        c;
    if (other == nil) {
        nilstr ();
    }
    n = other->__length < __length? other->__length : __length;
    c = n == 0? 0 : memcmp (__bytes, other->__bytes, n);
    if (c < 0 || (c == 0 && __length < other->__length)) {
        return NSOrderedAscending;
    }
    if (c > 0 || __length > other->__length) {
        return NSOrderedDescending;
    }
    return NSOrderedSame;
}

- (BOOL) hasPrefix: (NSString *) prefix
{
    NSUInteger n;
    if (prefix == nil) {
        nilstr ();
    }
    n = prefix->__length;
    return n <= __length && (n == 0 || memcmp (__bytes, prefix->__bytes, n) == 0);
}

- (BOOL) hasSuffix: (NSString *) suffix
{
    NSUInteger n;
    if (suffix == nil) {
        nilstr ();
    }
    n = suffix->__length;
    return n <= __length && (n == 0 || memcmp (__bytes + (__length - n), suffix->__bytes, n) == 0);
}

- (NSString *) substringFromIndex: (NSUInteger) from
{
    if (from > __length) {
        past (from, __length);
    }
    return made (__bytes + from, __length - from);
}

- (NSString *) substringToIndex: (NSUInteger) to
{
    if (to > __length) {
        past (to, __length);
    }
    return made (__bytes, to);
}

- (NSString *) description
{
    return self;
}

@end



@implementation NSMutableString

- (id) initWithUTF8String: (const char *) bytes
{
    self = [super initWithUTF8String: bytes];
    if (self != nil && __length != 0) {
        __capacity = __length + 1;
    }
    return self;
}

- (void) appendString: (NSString *) other
{
    NSUInteger n;
    NSUInteger want;
    char*      b;

    if (other == nil) {
        nilstr ();
    }
    n = other->__length;
    if (n == 0) {
        return;
    }
    if (n > UINT_MAX - 1 - __length) {
        nomem ();
    }
    want = __length + n + 1;
    if (want > __capacity) {
        /* Twice what it needs, if that fits; other may be self, so its
        ** bytes are read from the new buffer
        */
        NSUInteger cap = want <= UINT_MAX / 2? want * 2 : want;
        if ((b = realloc (__bytes, cap)) == 0) {
            nomem ();
        }
        __bytes = b;
        __capacity = cap;
    }
    memmove (__bytes + __length, other->__bytes, n);
    __length += n;
    __bytes[__length] = '\0';
}

@end



@implementation NSConstantString

- (id) retain
{
    return self;
}

- (void) release
{
}

- (id) autorelease
{
    return self;
}

- (NSUInteger) retainCount
{
    return UINT_MAX;
}

- (void) dealloc
{
}

@end
