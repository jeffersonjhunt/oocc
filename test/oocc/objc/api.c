/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0, step B (oocc#184): main.c's test, its third module: the runtime's object API, from C, on main.c's and
** sub.c's classes. Objects made from the heap and freed (and Nil's); a class's superclass and name, and Nil's; a
** method found as a send finds it (a category's, an override, a class method, none, Nil); whether a class responds;
** a method's address, or the runtime's for one it lacks; conformance to a protocol adopted only through a category,
** only through a superclass, through a protocol, and to a second copy of a protocol's record, the same by its name;
** selectors by name, ld65's (the first and the last in its table) and new ones made at run time, and their names; a
** send from C through objc_msg_lookup, cached, to nil, and to a method the receiver lacks. A method an object lacks:
** Other has a doesNotRecognizeSelector: of its own, sent for it by a send (by __objc_msgSend and by a _stk entry) and
** through the address the runtime gives; Base has none, so the runtime says so and aborts, which the test catches
** (SIGABRT's handler, back by longjmp). The host's build (host.c) must print the same. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <setjmp.h>
#include "objctest.h"

static jmp_buf back;
static id dnr_self;
static SEL dnr_sel;
static int dnr_count, aborts;

void other_dnr (id self, SEL sel, SEL missing)
/* Other's doesNotRecognizeSelector:, which must not return: back to the check */
{
    (void) sel;
    dnr_self = self;
    dnr_sel = missing;
    ++dnr_count;
    longjmp (back, 1);
}

static void onabort (int sig)
/* SIGABRT: back to the check */
{
    (void) sig;
    ++aborts;
    longjmp (back, 1);
}

static int named (const char __far *a, const char *b)
/* 1 if the far string a is b (0 is no string) */
{
    if (a == 0) {
        return 0;
    }
    for (; *a == *b; ++a, ++b) {
        if (*a == '\0') {
            return 1;
        }
    }
    return 0;
}

static int zeros (const unsigned char __far *p, unsigned from, unsigned to)
/* 1 if p's bytes from to to (not included) are 0 */
{
    for (; from < to; ++from) {
        if (p[from] != 0) {
            return 0;
        }
    }
    return 1;
}

void api (void)
{
    id obj, b, o;
    unsigned char __far *bytes;
    SEL s1, s2;
    IMP imp;
    struct pt p;

    /* Objects from the heap */
    obj = class_createInstance (BaseClass, 6);
    bytes = (unsigned char __far *) obj;
    check (67, obj != nil && obj->isa == BaseClass &&                           /* the 6 bytes past isa, zeroed */
               zeros (bytes, sizeof (struct objc_object), sizeof (struct objc_object) + 6), 1);
    bytes[sizeof (struct objc_object) + 5] = 0x5A;
    check (68, _objc_msgSend (obj, OBJC_SEL (add_C), 4), 5);                  /* a send to it */
    check (69, object_getClass (obj) == BaseClass && object_getClass (nil) == Nil, 1);
    check (70, class_createInstance (Nil, 0) == nil, 1);
    check (71, object_dispose (obj) == nil && object_dispose (nil) == nil, 1);
    obj = class_createInstance (SubClass, 0);
    check (72, obj != nil && obj->isa == SubClass && _objc_msgSend (obj, OBJC_SEL (add_C), 1) == 101, 1);
    object_dispose (obj);

    /* A class's fields */
    check (73, class_getSuperclass (SubClass) == BaseClass && class_getSuperclass (BaseClass) == Nil &&
               class_getSuperclass (Nil) == Nil, 1);
    check (74, named (class_getName (SubClass), "Sub") + named (class_getName (BaseClass->isa), "Base") +
               named (class_getName (Nil), "nil"), 3);

    /* Methods, as a send finds them */
    check (75, class_getInstanceMethod (BaseClass, OBJC_SEL (kind_C))->imp == (IMP) extra_kind, 1); /* the category's */
    check (76, class_getInstanceMethod (SubClass, OBJC_SEL (add_C))->imp == (IMP) sub_add, 1);       /* an override */
    check (77, class_getInstanceMethod (SubClass->isa, OBJC_SEL (count_C))->imp == (IMP) base_count, 1);
    check (78, class_getInstanceMethod (BaseClass, OBJC_SEL (twice_C)) == 0 &&
               class_getInstanceMethod (Nil, OBJC_SEL (add_C)) == 0, 1);
    check (79, class_respondsToSelector (SubClass, OBJC_SEL (triple_C)) * 1000 +         /* a superclass's category's */
               class_respondsToSelector (OtherClass, OBJC_SEL (triple_C)) * 100 +
               class_respondsToSelector (BaseClass->isa, OBJC_SEL (version_C)) * 10 +
               class_respondsToSelector (Nil, OBJC_SEL (add_C)), 1010);
    check (80, class_getMethodImplementation (SubClass, OBJC_SEL (add_C)) == (IMP) sub_add &&
               class_getMethodImplementation (Nil, OBJC_SEL (add_C)) == 0, 1);

    /* Protocols */
    check (81, class_conformsToProtocol (PlainClass, TriplingProtocol), 1);   /* only through Base's category */
    check (82, class_conformsToProtocol (SubClass, AddingProtocol), 1);         /* only through its superclass */
    check (83, class_conformsToProtocol (SubClass, RootProtocol), 1);           /* through Adding */
    check (84, class_conformsToProtocol (OtherClass, TriplingProtocol) * 10 +
               class_conformsToProtocol (Nil, RootProtocol), 0);
    check (85, class_conformsToProtocol (BaseClass, 0), 0);
    check (86, RootCopyProtocol != RootProtocol, 1);                             /* a second copy ... */
    check (87, class_conformsToProtocol (OtherClass, RootCopyProtocol), 1);      /* ... the same protocol by name */
    check (88, protocol_conformsToProtocol (AddingProtocol, RootCopyProtocol) * 10 +
               protocol_conformsToProtocol (RootCopyProtocol, AddingProtocol), 10);
    check (89, named (protocol_getName (RootCopyProtocol), "Root"), 1);

    /* Selectors by name */
    check (90, sel_registerName ("add:") == OBJC_SEL (add_C) &&                 /* the table's first */
               sel_registerName ("version:") == OBJC_SEL (version_C) &&         /* and its last */
               sel_getUid ("kind:") == OBJC_SEL (kind_C) &&
               sel_registerName ("doesNotRecognizeSelector:") == OBJC_SEL (doesNotRecognizeSelector_C), 1);
    s1 = sel_registerName ("frobnicate:");
    s2 = sel_registerName ("aaa");
    check (91, s1 > OBJC_SEL (version_C) && s1 % 8 == 0 && s2 == s1 + 8, 1);    /* new ones, numbered on */
    check (92, sel_registerName ("frobnicate:") == s1 && sel_getUid ("aaa") == s2, 1);
    check (93, named (sel_getName (s1), "frobnicate:") + named (sel_getName (s2), "aaa") +
               named (sel_getName (OBJC_SEL (load)), "load"), 3);
    check (94, sel_getName (s2 + 8) == 0 && sel_getName (s1 + 1) == 0, 1);      /* not a selector */

    /* A send from C */
    b = (id) BaseClass;
    imp = objc_msg_lookup (b, OBJC_SEL (count_C));
    check (95, ((int (*) (id, SEL, int)) imp) (b, OBJC_SEL (count_C), 1), 3);   /* Base's +count: */
    o = class_createInstance (OtherClass, 0);
    imp = objc_msg_lookup (o, OBJC_SEL (add_C));
    check (96, ((int (*) (id, SEL, int)) imp) (o, OBJC_SEL (add_C), 1), 1001);
    imp = objc_msg_lookup (o, OBJC_SEL (add_C));                                 /* cached */
    check (97, ((int (*) (id, SEL, int)) imp) (o, OBJC_SEL (add_C), 2), 1002);
    imp = objc_msg_lookup (nil, OBJC_SEL (add_C));
    check (98, ((int (*) (id, SEL, int)) imp) (nil, OBJC_SEL (add_C), 1), 0);

    /* A method an object lacks: Other's doesNotRecognizeSelector: */
    if (setjmp (back) == 0) {
        _objc_msgSend (o, OBJC_SEL (triple_C), 1);                               /* by __objc_msgSend */
    }
    check (99, dnr_count == 1 && dnr_self == o && dnr_sel == OBJC_SEL (triple_C), 1);
    if (setjmp (back) == 0) {
        p = send_point (o, OBJC_SEL (point_C), 1);                               /* by a _stk entry */
        dnr_count += p.x;                                                        /* (not reached) */
    }
    check (100, dnr_count == 2 && dnr_self == o && dnr_sel == OBJC_SEL (point_C), 1);
    if (setjmp (back) == 0) {
        imp = objc_msg_lookup (o, s1);                                           /* through objc_msg_lookup */
        ((void (*) (id, SEL)) imp) (o, s1);
    }
    check (101, dnr_count == 3 && dnr_self == o && dnr_sel == s1, 1);
    if (setjmp (back) == 0) {
        imp = class_getMethodImplementation (OtherClass, OBJC_SEL (twice_C));    /* the runtime's address */
        ((void (*) (id, SEL)) imp) (o, OBJC_SEL (twice_C));
    }
    check (102, dnr_count == 4 && dnr_sel == OBJC_SEL (twice_C), 1);
    object_dispose (o);

    /* Base has none: the runtime says so and aborts */
    fflush (stdout);
    obj = class_createInstance (BaseClass, 0);
    signal (SIGABRT, onabort);
    if (setjmp (back) == 0) {
        _objc_msgSend (obj, OBJC_SEL (twice_C), 1);
    }
    signal (SIGABRT, SIG_DFL);
    object_dispose (obj);
    check (103, aborts * 10 + dnr_count, 14);
}
