/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc 1.5: <far.h>, far data (spec/abi-65816.md 9.10). `far' is a macro
** for the __far qualifier here, so that a program that doesn't include this
** header may use the name for its own. And string.h's functions for far
** pointers, by the names Turbo C gave them: each takes and returns its
** pointers far. In MEDIUM they are LARGE's routines; in LARGE, where every
** pointer is far already, each is the plain function under a second name.
*/

#ifndef _OOCC_FAR_H
#define _OOCC_FAR_H

#ifndef _OOCLIB_SIZE_T_DEFINED
#define _OOCLIB_SIZE_T_DEFINED _OOCLIB_SIZE_T_DEFINED
#include "ooclib/_OOCLIB_internal.h"
typedef _OOCLIB_size_t size_t;
#endif

#define far __far

void __far *_fmemchr (const void __far *s, int c, size_t n);
int _fmemcmp (const void __far *s1, const void __far *s2, size_t n);
void __far *_fmemcpy (void __far *s1, const void __far *s2, size_t n);
void __far *_fmemmove (void __far *s1, const void __far *s2, size_t n);
void __far *_fmemset (void __far *s, int c, size_t n);
char __far *_fstrcat (char __far *s1, const char __far *s2);
char __far *_fstrchr (const char __far *s, int c);
int _fstrcmp (const char __far *s1, const char __far *s2);
char __far *_fstrcpy (char __far *s1, const char __far *s2);
size_t _fstrlen (const char __far *s);
char __far *_fstrncat (char __far *s1, const char __far *s2, size_t n);
int _fstrncmp (const char __far *s1, const char __far *s2, size_t n);
char __far *_fstrncpy (char __far *s1, const char __far *s2, size_t n);
char __far *_fstrrchr (const char __far *s, int c);
char __far *_fstrstr (const char __far *s1, const char __far *s2);

#endif
