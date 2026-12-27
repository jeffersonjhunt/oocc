/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's classes, declared for base.m and asub.m, which implement them. Base, a root
** adopting Adding, and Other, a second root adopting Root (base.m); ASub, a subclass of Base with a +load (its name
** sorts before Base's in ld65's table of classes, so that +load must still go to Base first), and Plain, a subclass
** of Base with no methods (asub.m). The protocols are baseclass.s's records until the front end writes them (step
** F). Each list's methods are in the order its @implementation defines them. */

@interface Base <Adding>
+ (void) initialize;
+ (int) count: (int) x;
+ (void) load;
- (int) add: (int) x;
- (int) kind: (int) x;
- (int) sum: (int) n, ...;
- (struct pt) point: (int) k;
@end

@interface Other <Root>
+ (void) initialize;
- (int) add: (int) x;
- (void) doesNotRecognizeSelector: (SEL) missing;
@end

@interface ASub : Base
+ (void) load;
- (int) add: (int) x;
- (int) twice: (int) x;
- (struct pt) point: (int) k;
@end

@interface Plain : Base
@end
