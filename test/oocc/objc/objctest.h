/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 2.0's groundwork (oocc#117, oocc#118): what main.c, sub.c, api.c, base.m and asub.m share. Built by cc65,
** the runtime is oocc's (<objc/objc.h>, libsrc/objc/), the classes' records are the front end's, from base.m and
** asub.m (oocc#186), and the protocols, the categories and the far pointers to them are baseclass.s's and
** subclass.s's; built by the host's C compiler, they are host.c's, which does the same in C, with base.c and asub.c. */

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
extern const Class PlainClass;          /* Base's subclass with no methods (asub.m) */
extern const Class CounterClass, TallyClass;    /* with instance variables (asub.m, R242-2) */

/* Counter's and Tally's instances as C lays them out, which the front end's layout must be: Counter's variables after
** Base's isa, Tally's after Counter's */
struct counter_layout {
    Class isa;
    int count;
    char tag;
};
struct tally_layout {
    struct counter_layout counter;
    long total;
    int last;
};

/* The protocols (oocc#183), the same way: Root, Adding <Root> (adopted by Base) and Tripling (by Base's category) */
typedef const struct objc_protocol __far *Proto;
extern const Proto RootProtocol, AddingProtocol, TriplingProtocol;
extern const Proto RootCopyProtocol;    /* a second copy of Root's record, another module's (oocc#184) */

/* The host's build: host.c's messenger, each send by the prototype of the methods it reaches here (built by cc65,
** each is a message expression, oocc#117) */
#ifndef __OOCC__
int _objc_msgSend (id self, SEL sel, int x);
struct pt send_point (id self, SEL sel, int k);
int send_sum (id self, SEL sel, int n, ...);
int super_add (id self, SEL sel, int x);
int super_count (id self, SEL sel, int x);
struct pt super_point (id self, SEL sel, int k);
#endif

/* What +initialize has done: Base's (sent for ASub too, which has none of its own) and Other's */
extern int base_inits, other_inits;
extern id base_last;

/* What +load has done (oocc#183): each appends its digit to load_seq (Base 1, ASub 2, Base's category 3, Other's 4),
** adds +initialize's count so far to load_inits, and counts a self that isn't its class in load_wrong
*/
extern int load_seq, load_inits, load_wrong;

/* The methods (oocc#186): Base's and Other's (base.m, its host twin base.c), ASub's (asub.m, asub.c), by their C names
** (spec/abi-65816.md section 14), declared for C (an Objective-C file has its classes' @interface); and the categories'
** (main.c, sub.c), and api.c's doesNotRecognizeSelector:, Other's, which C writes until step E; not in a file
** that implements them (base.m, asub.m), whose @implementation gives their types */
#ifndef OBJCTEST_IMPL
void _c_Base_initialize (Class self, SEL _cmd);
int _c_Base_count_C (Class self, SEL _cmd, int x);
void _c_Base_load (Class self, SEL _cmd);
int _i_Base_add_C (id self, SEL _cmd, int x);
int _i_Base_kind_C (id self, SEL _cmd, int x);
int _i_Base_sum_C (id self, SEL _cmd, int n, ...);
struct pt _i_Base_point_C (id self, SEL _cmd, int k);
void _c_Other_initialize (Class self, SEL _cmd);
int _i_Other_add_C (id self, SEL _cmd, int x);
void _i_Other_doesNotRecognizeSelector_C (id self, SEL _cmd, SEL missing);
void _c_ASub_load (Class self, SEL _cmd);
int _c_ASub_twice_C (Class self, SEL _cmd, int x);
int _i_ASub_add_C (id self, SEL _cmd, int x);
int _i_ASub_twice_C (id self, SEL _cmd, int x);
struct pt _i_ASub_point_C (id self, SEL _cmd, int k);
int _i_Counter_add_C (id self, SEL _cmd, int x);
int _i_Counter_kind_C (id self, SEL _cmd, int count);
int _i_Tally_add_C (id self, SEL _cmd, int x);
#endif
void extra_load (id self, SEL sel);
void late_load (id self, SEL sel);
int extra_kind (id self, SEL sel, int x);
int extra_triple (id self, SEL sel, int x);
int extra_version (id self, SEL sel, int x);
void other_dnr (id self, SEL sel, SEL missing);

/* Each check's result, printed with its number (main.c); and the object API's checks (api.c, oocc#184) */
void check (int n, int got, int want);
void api (void);

#endif
