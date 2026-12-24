/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#117, oocc#118): what main.c and sub.c share. Built by cc65, the runtime is oocc's
** (<objc/objc.h>, libsrc/objc/) and the classes are baseclass.s's and subclass.s's records; built by the host's C
** compiler, they are host.c's, which does the same in C. */

#ifndef OBJCTEST_H
#define OBJCTEST_H

#ifdef __OOCC__
#include <objc/objc.h>
#else
#include "host.h"
#endif

struct pt {
    int x, y, z;
};

OBJC_SELECTOR (add_C);
OBJC_SELECTOR (kind_C);
OBJC_SELECTOR (count_C);
OBJC_SELECTOR (twice_C);
OBJC_SELECTOR (point_C);
OBJC_SELECTOR (sum_C);
OBJC_SELECTOR (triple_C);
OBJC_SELECTOR (version_C);
OBJC_SELECTOR (doesNotRecognizeSelector_C);
OBJC_SELECTOR (load);

/* The classes (in a far bank: C can't name them, so each is a far pointer the records' module gives) */
extern const Class BaseClass, SubClass, OtherClass;
extern const Class PlainClass;          /* Base's subclass with no methods (subclass.s) */

/* The protocols (oocc#183), the same way: Root, Adding <Root> (adopted by Base) and Tripling (by Base's category) */
typedef const struct objc_protocol __far *Proto;
extern const Proto RootProtocol, AddingProtocol, TriplingProtocol;
extern const Proto RootCopyProtocol;    /* a second copy of Root's record, another module's (oocc#184) */

/* The sends, each entry by the prototype of the methods it reaches here */
int _objc_msgSend (id self, SEL sel, int x);
struct pt send_point (id self, SEL sel, int k);
int send_sum (id self, SEL sel, int n, ...);
int super_add (id self, SEL sel, int x);
struct pt super_point (id self, SEL sel, int k);

/* What +initialize has done: Base's (sent for Sub too, which has none of its own) and Other's */
extern int base_inits, other_inits;
extern id base_last;

/* What +load has done (oocc#183): each appends its digit to load_seq (Base 1, Sub 2, Base's category 3, Other's 4),
** adds +initialize's count so far to load_inits, and counts a self that isn't its class in load_wrong
*/
extern int load_seq, load_inits, load_wrong;

/* The methods: Base's and Other's (main.c), Sub's and the category Base (Extra)'s (sub.c) */
int base_add (id self, SEL sel, int x);
int base_kind (id self, SEL sel, int x);
struct pt base_point (id self, SEL sel, int k);
int base_sum (id self, SEL sel, int n, ...);
void base_initialize (id self, SEL sel);
int base_count (id self, SEL sel, int x);
void base_load (id self, SEL sel);
void sub_load (id self, SEL sel);
void extra_load (id self, SEL sel);
void late_load (id self, SEL sel);
int other_add (id self, SEL sel, int x);
void other_initialize (id self, SEL sel);
void other_dnr (id self, SEL sel, SEL missing);
int sub_add (id self, SEL sel, int x);
int sub_twice (id self, SEL sel, int x);
struct pt sub_point (id self, SEL sel, int k);
int extra_kind (id self, SEL sel, int x);
int extra_triple (id self, SEL sel, int x);
int extra_version (id self, SEL sel, int x);

/* Each check's result, printed with its number (main.c); and the object API's checks (api.c, oocc#184) */
void check (int n, int got, int want);
void api (void);

#endif
