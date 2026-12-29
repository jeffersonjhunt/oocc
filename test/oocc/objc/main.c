/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#117, oocc#118): the Objective-C runtime (libsrc/objc/, spec/abi-65816.md section 14)
** in a program of two modules, its classes constant in a far bank, their records the front end's (oocc#186). main.c,
** base.m and baseclass.s: Base, a root, and Other, a second root; sub.m, asub.m and subclass.s: ASub, Base's
** subclass, and a category of Base, Extra, that adds an instance method and a class method and replaces one of
** Base's. Each send's result is printed with its check's number, and is what C works out for the method it should
** reach: a miss, then the same send cached; a method overridden and one inherited; a category's method, its
** replacement of the class's, and both inherited by the subclass; class methods, a category's among them;
** +initialize sent once a class (Base's for ASub, which has none); super sends; a struct result and a variadic
** method through the _stk entry; a nil receiver. A cache entry of another class, and one of another selector, copied
** into the entry a send probes, must not be taken for it; objc_getClass finds each class by name from ld65's table,
** and a selector's name comes from ld65's. And (oocc#183) protocols and +load: Base adopts Adding, which adopts
** Root, Other adopts Root, and the category adds Tripling and Root to Base, all read from the records (conformance
** through a protocol a protocol adopts, a superclass and a category; a protocol's name and selector lists); Base,
** ASub, the category and Late, a category of Other (which has none), each have a +load, sent before main() and
** before C's constructors, Base's before ASub's (though the table of classes lists ASub first, by its name), the
** classes' before the categories', once each (Base's not again for Plain), with the class as self, and sending no
** +initialize. The host's build (host.c, proto.c, base.c, asub.c and sub.c) must print the same. Its exit code is the
** first check that failed; all pass: 0. oocc#117: built by cc65 as Objective-C (--objc), each send is a message
** expression, a class method's receiver the class's name; the host's build compiles main() written with C calls to
** host.c's messenger instead, its twin. oocc#187: the categories and the protocols are from source, their records
** the front end's, each module with its own copy of a protocol's (so protocols are compared by name); then proto.m's
** checks. oocc#188: then NSObject's and NSAutoreleasePool's, nsobject.m's, refcount.m's and pool.m's (ns.h). */

#include <stdio.h>
#include <stdarg.h>
#include "objctest.h"
#include "ns.h"
#ifdef __OBJC__
#import "classes.h"
#endif

int base_inits, other_inits;
id base_last;
int load_seq, load_inits, load_wrong;
int ctor_seq = -1;

/* A constructor of C's: the runtime's +load has been sent by then */
void main_ctor (void) __attribute__ ((constructor));
void main_ctor (void)
{
    ctor_seq = load_seq;
}

#ifndef OBJC_ABORT     /* abort.c's program: check() alone */
#ifdef __OOCC__

/* The cache (libsrc/objc/cache.s): 8-byte entries, its mask an absolute symbol's value */
extern unsigned char _objc_cache[];
extern const char _objc_cache_mask[];

static unsigned entry (Class cls, SEL sel)
/* The offset of the cache entry a send of sel to an object of cls probes */
{
    return ((unsigned) (unsigned long) cls ^ sel) & (unsigned) (unsigned long) _objc_cache_mask;
}

static void copyentry (Class tocls, SEL tosel, Class fromcls, SEL fromsel)
/* The entry for fromcls and fromsel copied into the one tocls and tosel probe, if they differ */
{
    unsigned to = entry (tocls, tosel), from = entry (fromcls, fromsel);
    unsigned i;

    if (to != from) {
        for (i = 0; i < 8; ++i) {
            _objc_cache[to + i] = _objc_cache[from + i];
        }
    }
}

static int cached (Class cls, SEL sel)
/* 1 if the cache entry a send of sel to an object of cls probes holds them (oocc#184) */
{
    unsigned e = entry (cls, sel);

    return (_objc_cache[e] | _objc_cache[e + 1] << 8) == sel &&
           (_objc_cache[e + 2] | _objc_cache[e + 3] << 8) == (unsigned) (unsigned long) cls;
}

#else

/* The host's runtime has no cache to fill */
#define copyentry(tocls, tosel, fromcls, fromsel)
#define cached(cls, sel) 1

#endif

static int samefar (const char __far *a, const char __far *b)
/* 1 if the far strings a and b are the same */
{
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int protoconforms (Proto p, Proto want)
/* 1 if p is want or adopts it, itself or through a protocol it adopts; oocc#187: by their names, each module having
** its own copy of a protocol's record */
{
    unsigned i;

    if (samefar (p->name, want->name)) {
        return 1;
    }
    for (i = 0; i < p->protocol_count; ++i) {
        if (protoconforms (p->protocols[i], want)) {
            return 1;
        }
    }
    return 0;
}

static int listconforms (const Proto __far *l, unsigned n, Proto want)
/* 1 if a protocol of the list l, of n, conforms to want */
{
    for (; n != 0; --n, ++l) {
        if (protoconforms (*l, want)) {
            return 1;
        }
    }
    return 0;
}

static int conforms (Class cls, Proto want)
/* 1 if cls, a category of it, or a superclass or a category of one adopts want */
{
    const struct objc_category __far *c;

    for (; cls != Nil; cls = cls->super_class) {
        if (listconforms (cls->protocols, cls->protocol_count, want)) {
            return 1;
        }
        for (c = cls->state->categories; c != 0; c = c->state->next) {
            if (listconforms (c->protocols, c->protocol_count, want)) {
                return 1;
            }
        }
    }
    return 0;
}

static int namedas (const char __far *a, const char *b)
/* 1 if the far string a is b */
{
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int sels (const SEL __far *l, unsigned n)
/* The selector list l, of n, as a number: each selector's digit (add: 1, count: 2, kind: 3, sum: 4, triple: 5,
** version: 6; any other 9) in turn
*/
{
    int r = 0;

    for (; n != 0; --n, ++l) {
        r = r * 10 + (*l == OBJC_SEL (add_C) ? 1 : *l == OBJC_SEL (count_C) ? 2 : *l == OBJC_SEL (kind_C) ? 3 :
                      *l == OBJC_SEL (sum_C) ? 4 : *l == OBJC_SEL (triple_C) ? 5 : *l == OBJC_SEL (version_C) ? 6 : 9);
    }
    return r;
}

#endif
static int failed;

void check (int n, int got, int want)
/* Say check n's result; the first that isn't what it should be is the exit code */
{
    printf ("%d: %d\n", n, got);
    if (got != want && failed == 0) {
        failed = n;
    }
}

#ifndef OBJC_ABORT     /* abort.c's program has its own main() */
static struct objc_object base_obj, sub_obj, other_obj;

#ifdef __OBJC__
int main (void)
{
    static const char add[] = "add:";
    const char __far *name;
    id b, s, o, B, S, c, t;
    struct counter_layout __far *cl;
    struct tally_layout __far *tl;
    struct pt p;
    unsigned i;
    int same;

    base_obj.isa = BaseClass;
    sub_obj.isa = SubClass;
    other_obj.isa = OtherClass;
    b = &base_obj;
    s = &sub_obj;
    o = &other_obj;
    B = (id) BaseClass;
    S = (id) SubClass;

    check (1, base_inits, 0);
    check (2, [b add: 1], 2);                                           /* a miss, after +initialize */
    check (3, base_inits, 1);
    check (4, base_last == B, 1);
    check (5, [b add: 1], 2);                                           /* cached */
    check (6, [s add: 1], 101);                                         /* overridden */
    check (7, base_inits, 2);                                           /* Base's +initialize, for ASub */
    check (8, base_last == S, 1);
    check (9, [b kind: 2], 22);                                         /* the category's, in place of Base's */
    check (10, [s kind: 2], 22);                                        /* and inherited */
    check (11, [s kind: 2], 22);                                        /* cached */
    check (12, [b triple: 3], 9);                                       /* added by the category */
    check (13, [s triple: 4], 12);                                      /* and inherited */
    check (14, [Base count: 5], 7);                                     /* a class method */
    check (15, [ASub count: 5], 7);                                     /* inherited, from the metaclass */
    check (113, [ASub twice: 5], 14);                                   /* super from a class method (R243-8) */
    check (16, [B version: 1], 8);                                      /* the category's class method */
    check (17, [S version: 2], 9);                                      /* and inherited */
    check (18, other_inits, 0);
    check (19, [o add: 1], 1001);                                       /* the other root */
    check (20, [o add: 2], 1002);
    check (21, other_inits, 1);                                         /* once */
    check (22, base_inits, 2);                                          /* still */

    _objc_flush ();
    check (23, [s twice: 4], 10);                                       /* a super send, missed */
    check (24, [s twice: 4], 10);                                       /* and cached */
    p = [s point: 3];                                                   /* _stk, and a super send by _stk */
    check (25, p.x * 100 + p.y * 10 + p.z, 469);
    p = [s point: 5];
    check (26, p.x * 100 + p.y * 10 + p.z, 715);
    p = [b point: 2];
    check (27, p.x * 100 + p.y * 10 + p.z, 246);
    check (103, cached (BaseClass, OBJC_SEL (point_C)), 1);             /* a _stk send fills its entry */
    check (28, [b sum: 3, 100, 20, 3], 123);                            /* variadic, by _stk */
    check (29, [s sum: 2, 7, 8], 15);
    check (30, [nil add: 1], 0);                                        /* nil */
    check (31, base_inits * 10 + other_inits, 21);                      /* +initialize once a class, after a flush */

    /* Base's entry for add: in the entry ASub's add: probes, and in Other's: a class's entry isn't another's */
    check (32, [b add: 1], 2);
    copyentry (SubClass, OBJC_SEL (add_C), BaseClass, OBJC_SEL (add_C));
    check (33, [s add: 1], 101);
    check (34, [b add: 1], 2);
    copyentry (OtherClass, OBJC_SEL (add_C), BaseClass, OBJC_SEL (add_C));
    check (35, [o add: 1], 1001);
    /* and in the entry Base's kind: probes: a selector's entry isn't another's */
    check (36, [b add: 1], 2);
    copyentry (BaseClass, OBJC_SEL (kind_C), BaseClass, OBJC_SEL (add_C));
    check (37, [b kind: 1], 21);

    /* Each class by its name, from ld65's table of classes; and names that aren't one */
    check (38, objc_getClass ("Base") == BaseClass, 1);
    check (39, objc_getClass ("ASub") == SubClass, 1);
    check (40, objc_getClass ("Other") == OtherClass, 1);
    check (41, objc_getClass ("Su") == Nil, 1);
    check (42, objc_getClass ("Extra") == Nil, 1);

    /* The selector's name, from ld65's table */
    name = sel_getName (OBJC_SEL (add_C));
    same = 1;
    for (i = 0; i < sizeof add; ++i) {
        if (name[i] != add[i]) {
            same = 0;
        }
    }
    check (43, same, 1);

    /* Protocols, from the records (oocc#183) */
    check (44, conforms (BaseClass, AddingProtocol), 1);                /* adopted */
    check (45, conforms (BaseClass, RootProtocol), 1);                  /* through Adding, and the category */
    check (46, conforms (BaseClass, TriplingProtocol), 1);              /* through the category */
    check (47, conforms (SubClass, AddingProtocol), 1);                 /* inherited */
    check (48, conforms (SubClass, TriplingProtocol), 1);               /* and the category's */
    check (49, conforms (OtherClass, RootProtocol), 1);
    check (50, conforms (OtherClass, AddingProtocol), 0);
    check (51, conforms (OtherClass, TriplingProtocol), 0);
    check (52, protoconforms (AddingProtocol, RootProtocol), 1);
    check (53, protoconforms (RootProtocol, AddingProtocol), 0);
    check (54, SubClass->protocol_count * 10 + BaseClass->isa->protocol_count, 0);  /* none of their own */
    check (55, namedas (AddingProtocol->name, "Adding") + namedas (RootProtocol->name, "Root") +
               namedas (TriplingProtocol->name, "Tripling"), 3);
    check (56, AddingProtocol->isa == Nil, 1);
    check (57, sels (AddingProtocol->methods, AddingProtocol->method_count), 1);
    check (58, sels (AddingProtocol->class_methods, AddingProtocol->class_method_count), 2);
    check (59, sels (AddingProtocol->optional_methods, AddingProtocol->optional_method_count), 4);
    check (60, sels (AddingProtocol->optional_class_methods, AddingProtocol->optional_class_method_count), 6);
    check (61, sels (RootProtocol->methods, RootProtocol->method_count) * 10 + RootProtocol->class_method_count +
               RootProtocol->optional_method_count + RootProtocol->optional_class_method_count +
               RootProtocol->protocol_count, 30);
    check (62, sels (TriplingProtocol->methods, TriplingProtocol->method_count), 5);

    /* +load, before main() (oocc#183) */
    check (63, load_seq, 1234);                                         /* Base, ASub, then the categories */
    check (64, ctor_seq, 1234);                                         /* before C's constructors */
    check (65, load_inits, 0);                                          /* no +initialize sent by them */
    check (66, load_wrong, 0);                                          /* each with its class as self */

    api ();

    /* Instance variables by their bare names (oocc#186, R242-2), after api()'s checks (Counter's +initialize is Base's,
    ** which counts): Counter's after Base's isa, Tally's after Counter's, where C's layout has them
    */
    c = class_createInstance (CounterClass, 0);
    t = class_createInstance (TallyClass, 0);
    check (104, CounterClass->instance_size == sizeof (struct counter_layout) &&
                TallyClass->instance_size == sizeof (struct tally_layout), 1);
    check (105, [c add: 5], 5);
    check (106, [c add: 2], 7);                                         /* kept in the object */
    check (107, [c kind: 100], 100 + 'c');                              /* a parameter hides count */
    cl = (struct counter_layout __far *) c;
    check (108, cl->count * 1000 + cl->tag, 7000 + 'c');
    check (109, [t add: 3], 3);
    check (110, [t add: 4], 4);
    tl = (struct tally_layout __far *) t;
    check (111, (int) tl->total * 100 + tl->last * 10 + tl->counter.count, 754);    /* 7, 4, and 2 * (3 + 4) */
    check (112, [t kind: 1], 1);                                        /* Counter's, inherited: tag 0 */
    object_dispose (c);
    object_dispose (t);

    proto ();                                                           /* oocc#187 */
    nsobject ();                                                        /* oocc#188 */
    refcount ();
    pool ();
    arpool ();                                                          /* oocc#248 */
    strings ();                                                         /* oocc#189 */
    return failed;
}
#else
/* The host's twin: each send a call to host.c's messenger, by the prototype of the methods it reaches */
int main (void)
{
    static const char add[] = "add:";
    const char __far *name;
    id b, s, o, B, S, c, t;
    struct counter_layout __far *cl;
    struct tally_layout __far *tl;
    struct pt p;
    unsigned i;
    int same;

    base_obj.isa = BaseClass;
    sub_obj.isa = SubClass;
    other_obj.isa = OtherClass;
    b = &base_obj;
    s = &sub_obj;
    o = &other_obj;
    B = (id) BaseClass;
    S = (id) SubClass;

    check (1, base_inits, 0);
    check (2, _objc_msgSend (b, OBJC_SEL (add_C), 1), 2);               /* a miss, after +initialize */
    check (3, base_inits, 1);
    check (4, base_last == B, 1);
    check (5, _objc_msgSend (b, OBJC_SEL (add_C), 1), 2);               /* cached */
    check (6, _objc_msgSend (s, OBJC_SEL (add_C), 1), 101);             /* overridden */
    check (7, base_inits, 2);                                           /* Base's +initialize, for ASub */
    check (8, base_last == S, 1);
    check (9, _objc_msgSend (b, OBJC_SEL (kind_C), 2), 22);             /* the category's, in place of Base's */
    check (10, _objc_msgSend (s, OBJC_SEL (kind_C), 2), 22);            /* and inherited */
    check (11, _objc_msgSend (s, OBJC_SEL (kind_C), 2), 22);            /* cached */
    check (12, _objc_msgSend (b, OBJC_SEL (triple_C), 3), 9);           /* added by the category */
    check (13, _objc_msgSend (s, OBJC_SEL (triple_C), 4), 12);          /* and inherited */
    check (14, _objc_msgSend (B, OBJC_SEL (count_C), 5), 7);            /* a class method */
    check (15, _objc_msgSend (S, OBJC_SEL (count_C), 5), 7);            /* inherited, from the metaclass */
    check (113, _objc_msgSend (S, OBJC_SEL (twice_C), 5), 14);
    check (16, _objc_msgSend (B, OBJC_SEL (version_C), 1), 8);          /* the category's class method */
    check (17, _objc_msgSend (S, OBJC_SEL (version_C), 2), 9);          /* and inherited */
    check (18, other_inits, 0);
    check (19, _objc_msgSend (o, OBJC_SEL (add_C), 1), 1001);           /* the other root */
    check (20, _objc_msgSend (o, OBJC_SEL (add_C), 2), 1002);
    check (21, other_inits, 1);                                         /* once */
    check (22, base_inits, 2);                                          /* still */

    _objc_flush ();
    check (23, _objc_msgSend (s, OBJC_SEL (twice_C), 4), 10);           /* a super send, missed */
    check (24, _objc_msgSend (s, OBJC_SEL (twice_C), 4), 10);           /* and cached */
    p = send_point (s, OBJC_SEL (point_C), 3);                          /* _stk, and a super send by _stk */
    check (25, p.x * 100 + p.y * 10 + p.z, 469);
    p = send_point (s, OBJC_SEL (point_C), 5);
    check (26, p.x * 100 + p.y * 10 + p.z, 715);
    p = send_point (b, OBJC_SEL (point_C), 2);
    check (27, p.x * 100 + p.y * 10 + p.z, 246);
    check (103, cached (BaseClass, OBJC_SEL (point_C)), 1);            /* a _stk send fills its entry */
    check (28, send_sum (b, OBJC_SEL (sum_C), 3, 100, 20, 3), 123);     /* variadic, by _stk */
    check (29, send_sum (s, OBJC_SEL (sum_C), 2, 7, 8), 15);
    check (30, _objc_msgSend (nil, OBJC_SEL (add_C), 1), 0);            /* nil */
    check (31, base_inits * 10 + other_inits, 21);                      /* +initialize once a class, after a flush */

    /* Base's entry for add: in the entry ASub's add: probes, and in Other's: a class's entry isn't another's */
    check (32, _objc_msgSend (b, OBJC_SEL (add_C), 1), 2);
    copyentry (SubClass, OBJC_SEL (add_C), BaseClass, OBJC_SEL (add_C));
    check (33, _objc_msgSend (s, OBJC_SEL (add_C), 1), 101);
    check (34, _objc_msgSend (b, OBJC_SEL (add_C), 1), 2);
    copyentry (OtherClass, OBJC_SEL (add_C), BaseClass, OBJC_SEL (add_C));
    check (35, _objc_msgSend (o, OBJC_SEL (add_C), 1), 1001);
    /* and in the entry Base's kind: probes: a selector's entry isn't another's */
    check (36, _objc_msgSend (b, OBJC_SEL (add_C), 1), 2);
    copyentry (BaseClass, OBJC_SEL (kind_C), BaseClass, OBJC_SEL (add_C));
    check (37, _objc_msgSend (b, OBJC_SEL (kind_C), 1), 21);

    /* Each class by its name, from ld65's table of classes; and names that aren't one */
    check (38, objc_getClass ("Base") == BaseClass, 1);
    check (39, objc_getClass ("ASub") == SubClass, 1);
    check (40, objc_getClass ("Other") == OtherClass, 1);
    check (41, objc_getClass ("Su") == Nil, 1);
    check (42, objc_getClass ("Extra") == Nil, 1);

    /* The selector's name, from ld65's table */
    name = sel_getName (OBJC_SEL (add_C));
    same = 1;
    for (i = 0; i < sizeof add; ++i) {
        if (name[i] != add[i]) {
            same = 0;
        }
    }
    check (43, same, 1);

    /* Protocols, from the records (oocc#183) */
    check (44, conforms (BaseClass, AddingProtocol), 1);                /* adopted */
    check (45, conforms (BaseClass, RootProtocol), 1);                  /* through Adding, and the category */
    check (46, conforms (BaseClass, TriplingProtocol), 1);              /* through the category */
    check (47, conforms (SubClass, AddingProtocol), 1);                 /* inherited */
    check (48, conforms (SubClass, TriplingProtocol), 1);               /* and the category's */
    check (49, conforms (OtherClass, RootProtocol), 1);
    check (50, conforms (OtherClass, AddingProtocol), 0);
    check (51, conforms (OtherClass, TriplingProtocol), 0);
    check (52, protoconforms (AddingProtocol, RootProtocol), 1);
    check (53, protoconforms (RootProtocol, AddingProtocol), 0);
    check (54, SubClass->protocol_count * 10 + BaseClass->isa->protocol_count, 0);  /* none of their own */
    check (55, namedas (AddingProtocol->name, "Adding") + namedas (RootProtocol->name, "Root") +
               namedas (TriplingProtocol->name, "Tripling"), 3);
    check (56, AddingProtocol->isa == Nil, 1);
    check (57, sels (AddingProtocol->methods, AddingProtocol->method_count), 1);
    check (58, sels (AddingProtocol->class_methods, AddingProtocol->class_method_count), 2);
    check (59, sels (AddingProtocol->optional_methods, AddingProtocol->optional_method_count), 4);
    check (60, sels (AddingProtocol->optional_class_methods, AddingProtocol->optional_class_method_count), 6);
    check (61, sels (RootProtocol->methods, RootProtocol->method_count) * 10 + RootProtocol->class_method_count +
               RootProtocol->optional_method_count + RootProtocol->optional_class_method_count +
               RootProtocol->protocol_count, 30);
    check (62, sels (TriplingProtocol->methods, TriplingProtocol->method_count), 5);

    /* +load, before main() (oocc#183) */
    check (63, load_seq, 1234);                                         /* Base, ASub, then the categories */
    check (64, ctor_seq, 1234);                                         /* before C's constructors */
    check (65, load_inits, 0);                                          /* no +initialize sent by them */
    check (66, load_wrong, 0);                                          /* each with its class as self */

    api ();

    /* Instance variables by their bare names (oocc#186, R242-2), after api()'s checks (Counter's +initialize is Base's,
    ** which counts): Counter's after Base's isa, Tally's after Counter's, where C's layout has them
    */
    c = class_createInstance (CounterClass, 0);
    t = class_createInstance (TallyClass, 0);
    check (104, CounterClass->instance_size == sizeof (struct counter_layout) &&
                TallyClass->instance_size == sizeof (struct tally_layout), 1);
    check (105, _objc_msgSend (c, OBJC_SEL (add_C), 5), 5);
    check (106, _objc_msgSend (c, OBJC_SEL (add_C), 2), 7);              /* kept in the object */
    check (107, _objc_msgSend (c, OBJC_SEL (kind_C), 100), 100 + 'c');   /* a parameter hides count */
    cl = (struct counter_layout __far *) c;
    check (108, cl->count * 1000 + cl->tag, 7000 + 'c');
    check (109, _objc_msgSend (t, OBJC_SEL (add_C), 3), 3);
    check (110, _objc_msgSend (t, OBJC_SEL (add_C), 4), 4);
    tl = (struct tally_layout __far *) t;
    check (111, (int) tl->total * 100 + tl->last * 10 + tl->counter.count, 754);    /* 7, 4, and 2 * (3 + 4) */
    check (112, _objc_msgSend (t, OBJC_SEL (kind_C), 1), 1);             /* Counter's, inherited: tag 0 */
    object_dispose (c);
    object_dispose (t);

    proto ();                                                           /* oocc#187 */
    nsobject ();                                                        /* oocc#188 */
    refcount ();
    pool ();
    arpool ();                                                          /* oocc#248 */
    strings ();                                                         /* oocc#189 */
    return failed;
}
#endif
#endif
