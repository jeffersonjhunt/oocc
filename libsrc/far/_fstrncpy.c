/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: <far.h>'s _fstrncpy() for SMALL and MEDIUM (spec/abi-65816.md 9.10): OOCLib's strncpy(), compiled for LARGE
** (cc65 --model large), where its pointers are 24 bits, under its far name; libsrc/Makefile takes LARGE's marker
** out. */

#define strncpy _fstrncpy
#include "../ooclib/functions/string/strncpy.c"
