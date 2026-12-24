/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 2.0, step B (oocc#184): object_getClass, class_getSuperclass and
** class_getName, a member together: each is a few bytes, and a program that
** reads one of a class's fields often reads the others.
*/

#include <objc/objc.h>



Class object_getClass (id obj)
/* obj's isa; Nil for nil */
{
    return obj != nil ? obj->isa : Nil;
}



Class class_getSuperclass (Class cls)
/* cls's superclass; Nil for a root or for Nil */
{
    return cls != Nil ? cls->super_class : Nil;
}



const char __far *class_getName (Class cls)
/* cls's name; "nil" for Nil */
{
    return cls != Nil ? cls->name : "nil";
}
