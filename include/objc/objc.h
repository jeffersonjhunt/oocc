/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0's groundwork (oocc#117): <objc/objc.h>, the Objective-C runtime's
** types and records, for the runtime (libsrc/objc/) and for code written by
** hand before oocc's front end writes it (doc/design/objc-message-send.md).
** 2.0, not yet frozen: what is here may still change.
**
** A method is an ordinary C function, T m (id self, SEL _cmd, ...). A send
** is a call of one of the messenger's entries with the method's own
** prototype (spec/abi-65816.md section 14): C code declares the entry
** itself, with that prototype, so this header declares none of them.
**
**   _objc_msgSend             self in A and X, _cmd at 4,s
**   _objc_msgSend_stk         a struct result (by a hidden address) or a
**                             variadic method: self at 4,s, _cmd at 8,s;
**                             Y the result's size (oocc#117)
**   _objc_msgSendSuper        as _objc_msgSend, the superclass's low word
**   _objc_msgSendSuper_stk    in Y (which C can't set: assembly only)
*/

#ifndef _OBJC_OBJC_H
#define _OBJC_OBJC_H


/* A selector: ld65's number for its name (8, 16, ...), 0 for none */
typedef unsigned short SEL;

/* A class, and an object: far in every model, as the class records are */
typedef const struct objc_class __far *Class;
typedef struct objc_object {
    Class isa;
} __far *id;

/* A method's address, cast to the method's own type to call it */
typedef void (*IMP) (void);

/* The records' layout (spec/abi-65816.md section 14): the runtime exports
** __objc_abi_3, and every module that writes records imports it (in ca65,
** .forceimport), so that records written for another layout fail to link.
*/

#define nil ((id) 0)
#define Nil ((Class) 0)

/* A truth value, as Objective-C's */
typedef signed char BOOL;
#define YES ((BOOL) 1)
#define NO  ((BOOL) 0)

/* OBJC_SELECTOR (count) declares the selector `count', OBJC_SELECTOR
** (initWithX_Cy_C) the selector `initWithX:y:' (in a name, `__' is `_' and
** `_C' is `:'); OBJC_SEL (count) is its number, ld65's: in code, not in a
** static initializer (in LARGE, a 16-bit constant can't be made of an
** address there).
*/
#define OBJC_SELECTOR(m)        extern const char _sel_##m[]
#define OBJC_SEL(m)             ((SEL) (unsigned long) _sel_##m)

/* A method list's entry: 6 bytes */
struct objc_method {
    SEL         sel;
    IMP         imp;
};

/* A method, as class_getInstanceMethod finds it: its entry in a method list */
typedef const struct objc_method __far *Method;

struct objc_category;

/* A protocol: 42 bytes, constant, in the segment OBJC_CONST. Its selector
** lists are of SELs (2 bytes each): the methods an adopter must have, the
** class methods it must have, and the optional ones of each. A protocol it
** adopts is in its protocols list. Its identity is its name: each module may
** have its own copy, so two are the same protocol if their addresses or else
** their names are the same.
*/
struct objc_protocol {
    Class                               isa;            /* Nil (until a Protocol class) */
    const char __far                    *name;
    const struct objc_protocol __far * const __far *protocols;  /* those it adopts */
    unsigned                            protocol_count;
    const SEL __far                     *methods;       /* required instance methods */
    unsigned                            method_count;
    const SEL __far                     *class_methods; /* required class methods */
    unsigned                            class_method_count;
    const SEL __far                     *optional_methods;
    unsigned                            optional_method_count;
    const SEL __far                     *optional_class_methods;
    unsigned                            optional_class_method_count;
    unsigned                            size;           /* the record's size in bytes: 42 */
    unsigned                            flags;          /* none yet: 0 */
};

/* What changes of a class: in RAM, one a class, shared with its metaclass */
#define OBJC_INITIALIZED        0x0001          /* +initialize has been sent */
#define OBJC_LOADED             0x0002          /* +load has been sent */
struct objc_class_state {
    unsigned                            flags;          /* OBJC_INITIALIZED, OBJC_LOADED */
    Class                               cls;            /* the class (not the metaclass) */
    const struct objc_category __far    *categories;    /* its categories, linked before main(); Nil at first */
};

/* A class or a metaclass: 30 bytes, constant, in the segment OBJC_CLASS. Every
** class and metaclass of a program is in one bank, so the low word of its
** address names it. Each class (not a metaclass) is listed in ld65's table of
** classes, .CONDES type 5: __OBJC_CLASSTAB__, __OBJC_CLASSCOUNT__ entries.
** Before main(), after the categories are linked, the runtime sends +load to
** each class that has one of its own (its metaclass's method list, not a
** category's or its superclass's), a superclass before its subclasses, then
** to each category that has one (its class methods).
*/
struct objc_class {
    Class                               isa;            /* the metaclass (a metaclass's: the root's) */
    Class                               super_class;    /* Nil for a root (a root's metaclass's: the root) */
    const char __far                    *name;
    const struct objc_method __far      *methods;
    unsigned                            method_count;
    unsigned                            instance_size;
    struct objc_class_state __far       *state;
    const struct objc_protocol __far * const __far *protocols;  /* those it adopts (a metaclass's: none) */
    unsigned                            protocol_count;
};

/* What changes of a category: in RAM (BSS), one a category */
struct objc_category_state {
    const struct objc_category __far    *next;          /* the class's next category */
};

/* A category: 30 bytes, constant, in the segment OBJC_CONST, listed in ld65's
** table of categories, .CONDES type 6: __OBJC_CATTAB__, __OBJC_CATCOUNT__
** entries. Before main(), the runtime (a constructor of priority 32) links
** each into its class's state record. A send searches a class's categories'
** methods before its own (a category's method replaces the class's), then
** its superclass's in the same way.
*/
struct objc_category {
    Class                               cls;            /* the class (not the metaclass) it adds to */
    const char __far                    *name;
    const struct objc_method __far      *methods;       /* instance methods */
    unsigned                            method_count;
    const struct objc_method __far      *class_methods;
    unsigned                            class_method_count;
    struct objc_category_state __far    *state;
    const struct objc_protocol __far * const __far *protocols;  /* those it adds to its class */
    unsigned                            protocol_count;
};

/* The class named name, from ld65's table of classes; Nil if there is none */
Class objc_getClass (const char __far *name);

/* The selector's name, from ld65's table, or sel_registerName's for one made
** at run time; 0 for a number that is neither
*/
const char __far *sel_getName (SEL sel);

/* Empty the method cache (after a class's methods change, or to time a miss) */
void _objc_flush (void);

/* The runtime's object API (oocc#184). Only objc_msg_lookup sends +initialize. */

/* A new object of cls: instance_size + extra bytes from the heap, zeroed, its
** isa cls; nil if cls is Nil or the heap is full. Free it only with
** object_dispose, never free(): the allocation may hold more than the object.
*/
id class_createInstance (Class cls, unsigned extra);

/* Free an object class_createInstance made; nil does nothing. Returns nil. */
id object_dispose (id obj);

/* obj's class (its isa); Nil for nil */
Class object_getClass (id obj);

/* cls's superclass; Nil for a root or for Nil */
Class class_getSuperclass (Class cls);

/* cls's name; "nil" for Nil */
const char __far *class_getName (Class cls);

/* The method for sel that an object of cls has (a metaclass: the class
** methods), its categories' first at each class, then up; 0 if there is none
** or cls is Nil
*/
Method class_getInstanceMethod (Class cls, SEL sel);

/* YES if an object of cls has a method for sel */
BOOL class_respondsToSelector (Class cls, SEL sel);

/* The method for sel an object of cls runs, as class_getInstanceMethod finds
** it; if there is none, the runtime's, which sends doesNotRecognizeSelector:
** (as a send would); 0 if cls is Nil. The runtime's is for a call with self in
** A and X (__objc_msgSend's form): for a method with a struct result or a
** variadic one, ask class_respondsToSelector first (a _stk form may come later).
*/
IMP class_getMethodImplementation (Class cls, SEL sel);

/* YES if cls or a category of it adopts protocol, itself or through a
** protocol it adopts; not a superclass, as Apple's and GNU's runtimes (NSObject's
** -conformsToProtocol:, step G, walks up the superclasses). A metaclass adopts
** none. Two protocol records are the same protocol if their addresses are, or
** else their names (spec/abi-65816.md section 14). Adoption must be acyclic.
*/
BOOL class_conformsToProtocol (Class cls, const struct objc_protocol __far *protocol);

/* YES if proto is other, or adopts it (by the same rule) */
BOOL protocol_conformsToProtocol (const struct objc_protocol __far *proto,
                                  const struct objc_protocol __far *other);

/* The protocol's name */
const char __far *protocol_getName (const struct objc_protocol __far *proto);

/* The selector named name: ld65's, or one made at run time, numbered past
** ld65's (8 * (__OBJC_SELCOUNT__ + 1) on), its name copied to the heap; 0 if
** the heap is full or there are 8,191 selectors. sel_getUid is the same.
*/
SEL sel_registerName (const char __far *name);
SEL sel_getUid (const char __far *name);

/* A send from C (performSelector:): the method a send of sel to self would
** run, through the cache, sending +initialize first as a send does; cast it to
** the method's own type and call it with self and sel. For nil, a method that
** returns 0; for a method self lacks, the runtime's, which sends
** doesNotRecognizeSelector:, for a call with self in A and X (its result a
** pointer's or an integer's): for a struct result or a variadic method, ask
** class_respondsToSelector first (a _stk form may come later).
*/
IMP objc_msg_lookup (id self, SEL sel);

#endif
