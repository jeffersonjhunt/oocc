/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step D (oocc#186): main.c's classes, declared for base.m and asub.m, which implement them. Base, a root
** adopting Adding, and Other, a second root adopting Root (base.m); ASub, a subclass of Base with a +load (its name
** sorts before Base's in ld65's table of classes, so that +load must still go to Base first), Plain, a subclass of
** Base with no methods, and (R242-2) Counter, Base's subclass with instance variables, and Tally, Counter's with
** more, whose methods use them by their bare names (asub.m). A subclass's overrides are declared by a superclass
** alone. Each list's methods are in the order its @implementation defines them. oocc#187: the protocols, whose
** records each module that uses them writes, its own copy: Root, with an instance method, and Adding, which adopts
** Root, with a method, a class method and an optional one of each; Tripling, with a method. And the categories:
** Extra, of Base (sub.m), which adds triple:, +version: and Tripling and Root to Base, replaces its kind: and has a
** +load; and Late, of Other (base.m), whose +load is Other's only one. Other defines Root's kind: with no declaration
** of its own. */

@protocol Root
- (int) kind: (int) x;
@end

@protocol Adding <Root>
- (int) add: (int) x;
+ (int) count: (int) x;
@optional
- (int) sum: (int) n, ...;
+ (int) version: (int) x;
@end

@protocol Tripling
- (int) triple: (int) x;
@end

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

@interface Base (Extra) <Tripling, Root>   /* kind: and +load replaced, declared by Base's */
- (int) triple: (int) x;
+ (int) version: (int) x;
@end

@interface Other (Late)
+ (void) load;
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
