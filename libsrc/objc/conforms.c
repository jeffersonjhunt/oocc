/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): class_conformsToProtocol,
** protocol_conformsToProtocol and protocol_getName. Two protocol records are
** the same protocol if their addresses are, or else their names: each module
** may have its own copy (spec/abi-65816.md section 14). Adoption must be
** acyclic: a protocol that adopts itself, through others, isn't ended.
*/

#include <far.h>
#include <objc/objc.h>

typedef const struct objc_protocol __far *Proto;



static BOOL same (Proto a, Proto b)
/* YES if a and b are one protocol */
{
    return a == b || _fstrcmp (a->name, b->name) == 0 ? YES : NO;
}



static BOOL inlist (const Proto __far *l, unsigned n, Proto want)
/* YES if a protocol of the list l, of n, is want or adopts it */
{
    for (; n != 0; --n, ++l) {
        if (protocol_conformsToProtocol (*l, want)) {
            return YES;
        }
    }
    return NO;
}



BOOL protocol_conformsToProtocol (Proto proto, Proto other)
/* YES if proto is other or adopts it */
{
    if (proto == 0 || other == 0) {
        return NO;
    }
    if (same (proto, other)) {
        return YES;
    }
    return inlist (proto->protocols, proto->protocol_count, other);
}



BOOL class_conformsToProtocol (Class cls, Proto protocol)
/* YES if cls or one of its categories adopts protocol (not a superclass: as
** Apple's and GNU's runtimes; a metaclass adopts none, its class's categories
** are its class's)
*/
{
    const struct objc_category __far *c;

    if (cls == Nil || protocol == 0) {
        return NO;
    }
    if (inlist (cls->protocols, cls->protocol_count, protocol)) {
        return YES;
    }
    if (cls->state->cls == cls) {
        for (c = cls->state->categories; c != 0; c = c->state->next) {
            if (inlist (c->protocols, c->protocol_count, protocol)) {
                return YES;
            }
        }
    }
    return NO;
}



const char __far *protocol_getName (Proto proto)
/* The protocol's name */
{
    return proto->name;
}
