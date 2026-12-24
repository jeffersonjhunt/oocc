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
**                             variadic method: self at 4,s, _cmd at 8,s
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
** __objc_abi_2, and every module that writes records imports it (in ca65,
** .forceimport), so that records written for another layout fail to link.
*/

#define nil ((id) 0)
#define Nil ((Class) 0)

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
    Class                               super_class;    /* Nil for a root */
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

/* The selector's name, from ld65's table */
const char __far *sel_getName (SEL sel);

/* Empty the method cache (after a class's methods change, or to time a miss) */
void _objc_flush (void);

#endif
