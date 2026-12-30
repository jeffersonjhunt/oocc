/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step H (oocc#189): NSString, NSMutableString and NSConstantString,
** by OpenStep's names, a small subset (libsrc/objc/NSString.m). oocc's strings
** are bytes, as the C library has them: -length counts bytes (not UTF-16
** units, as OpenStep's does), -characterAtIndex: gives one byte, and
** -UTF8String gives the bytes, ending in '\0', as a char pointer of the
** model's (2 bytes in MEDIUM, 4 in LARGE), which printf() and the rest take.
** A string's bytes may hold '\0' before their end; -UTF8String then reads as
** C does, to the first. An index past the end (-characterAtIndex: or a
** substring's) writes "objc: index N past a string of LENGTH" to stderr and
** calls abort(); so does nil for a string, "objc: nil string", given to
** -appendString:, -compare:, -hasPrefix: or -hasSuffix:, or as the bytes of
** +stringWithUTF8String: or -initWithUTF8String: (R266-1), where
** -isEqualToString: and -isEqual: answer NO. @"..." is an NSConstantString,
** constant, never freed: its -retain and -release do nothing. One thread, as
** NSObject's counts.
*/

#ifndef _FOUNDATION_NSSTRING_H
#define _FOUNDATION_NSSTRING_H

#include <Foundation/NSObject.h>

/* A character, as -characterAtIndex: gives it: here a byte */
typedef unsigned short unichar;

@interface NSString : NSObject
{
    NSUInteger __length;                /* oocc's: its bytes, not counting the '\0' after them */
    char *__bytes;                      /* oocc's: its bytes and a '\0'; 0 or a lone '\0' for the empty string */
}
+ (instancetype) stringWithUTF8String: (const char *) bytes;    /* a copy, autoreleased; nil if the heap is full */
- (instancetype) initWithUTF8String: (const char *) bytes;      /* a copy; nil if the heap is full */
- (NSUInteger) length;
- (unichar) characterAtIndex: (NSUInteger) index;
- (const char *) UTF8String;            /* the string's own bytes: valid while it is */
- (BOOL) isEqualToString: (NSString *) other;   /* the same bytes; NO for nil */
- (NSComparisonResult) compare: (NSString *) other;     /* by the bytes, unsigned, then the length */
- (BOOL) hasPrefix: (NSString *) prefix;
- (BOOL) hasSuffix: (NSString *) suffix;
- (NSString *) substringFromIndex: (NSUInteger) from;   /* from the byte at from to the end, autoreleased */
- (NSString *) substringToIndex: (NSUInteger) to;       /* the bytes before to, autoreleased */
@end

@interface NSMutableString : NSString
{
    NSUInteger __capacity;              /* oocc's: the bytes __bytes holds, its '\0' among them */
}
- (void) appendString: (NSString *) other;      /* itself too */
@end

/* @"...": its record (spec/abi-65816.md section 14) is the front end's, an
** NSString's instance, constant in OBJC_CONST, its bytes a C literal's, in
** RODATA (DATA with --writable-strings); @""'s a one-byte "\0", never 0. An
** empty string the library makes has 0 for its bytes, which -UTF8String
** still gives as ""
*/
@interface NSConstantString : NSString
@end

#endif
