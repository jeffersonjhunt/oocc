/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#188: a send of a selector nothing has. To an object of Lost, NSObject's subclass, it reaches Lost's
** -doesNotRecognizeSelector:, which says it was reached, on stderr, and sends [super doesNotRecognizeSelector:]:
** NSObject's names the selector, "objc: Lost doesn't respond to vanish", and calls abort() (exit 1), never returning
** (the runtime would say it again). With CLASS_SEND, to the class Lost, which has no such class method: it reaches the
** root's instance method, NSObject's (a root's metaclass's superclass being the root), which says the same once, and
** aborts. A program of its own, run in run816 only (test/oocc/run.sh checks its exit code and what it says). */

#include <stdio.h>
#import <Foundation/Foundation.h>

@protocol Ghost                         /* vanish's types, for the sends; nothing implements it */
- (void) vanish;
+ (void) vanish;
@end

@interface Lost : NSObject
@end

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
