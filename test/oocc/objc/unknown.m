/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: a send of a selector nothing has. To an object of Lost, NSObject's subclass, it reaches Lost's
** -doesNotRecognizeSelector:, which says it was reached, on stderr, and sends [super doesNotRecognizeSelector:]:
** NSObject's names the selector, "objc: Lost doesn't respond to vanish", and calls abort() (exit 1), never returning
** (the runtime would say it again). With CLASS_SEND, to the class Lost, which has no such class method: it reaches the
** root's instance method (a root's metaclass's superclass being the root), here Marker's, a category of NSObject that
** replaces its -doesNotRecognizeSelector:, which says so, then names the selector as NSObject's does and aborts; the
** runtime's own line, with no such link, has no marker. A program of its own, run in run816 only (test/oocc/run.sh
** checks its exit code and what it says). */

#include <stdio.h>
#include <stdlib.h>
#import <Foundation/Foundation.h>

@protocol Ghost                         /* vanish's types, for the sends; nothing implements it */
- (void) vanish;
+ (void) vanish;
@end

@interface Lost : NSObject
@end

#ifdef CLASS_SEND
@interface NSObject (Marker)
@end

@implementation NSObject (Marker)
- (void) doesNotRecognizeSelector: (SEL) aSelector
{
    const char __far *n = sel_getName (aSelector);
    fputs ("NSObject (Marker)'s -doesNotRecognizeSelector:\nobjc: Lost doesn't respond to ", stderr);
    while (*n != '\0') {
        fputc (*n++, stderr);
    }
    fputc ('\n', stderr);
    abort ();
}
@end
#endif

@implementation Lost
- (void) doesNotRecognizeSelector: (SEL) aSelector
{
    fputs ("Lost's -doesNotRecognizeSelector:\n", stderr);
    [super doesNotRecognizeSelector: aSelector];
}
@end

int main (void)
{
#ifdef CLASS_SEND
    Class k = [Lost class];
    [k vanish];
#else
    id o = [Lost new];
    [o vanish];
#endif
    return 0;                   /* not reached */
}
