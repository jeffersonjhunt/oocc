/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's classes, declared for base.m and asub.m, which implement them. Base, a root
** adopting Adding, and Other, a second root adopting Root (base.m); ASub, a subclass of Base with a +load (its name
** sorts before Base's in ld65's table of classes, so that +load must still go to Base first), Plain, a subclass of
** Base with no methods, and (R242-2) Counter, Base's subclass with instance variables, and Tally, Counter's with
** more, whose methods use them by their bare names (asub.m). A subclass's overrides are declared by a superclass
** alone. The protocols are baseclass.s's records until the front end writes them (step F). Each list's methods are
** in the order its @implementation defines them. */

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

@interface ASub : Base                  /* add: and point: overridden, declared by Base's alone (R242-1) */
+ (void) load;
+ (int) twice: (int) x;                 /* a class method's super send (oocc#117, R243-8) */
- (int) twice: (int) x;
@end

@interface Plain : Base
@end

/* oocc#117: the category Extra's methods (sub.c's, its records subclass.s's), declared for the sends to them until
** the front end has categories (step F): a class no file implements, so it has no records */
@interface Extra
- (int) triple: (int) x;
+ (int) version: (int) x;
@end

@interface Counter : Base               /* instance variables after Base's isa */
{
    int count;
    char tag;
}
@end

@interface Tally : Counter              /* and after Counter's */
{
    long total;
    int last;
}
@end
