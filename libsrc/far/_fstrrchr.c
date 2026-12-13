/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: <far.h>'s _fstrrchr() for SMALL and MEDIUM (spec/abi-65816.md 9.10): OOCLib's strrchr(), compiled for LARGE
** (cc65 --model large), where its pointers are 24 bits, under its far name; libsrc/Makefile takes LARGE's marker
** out. */

#define strrchr _fstrrchr
#include "../ooclib/functions/string/strrchr.c"
