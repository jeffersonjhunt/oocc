/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: <far.h>'s _fstrchr() for SMALL and MEDIUM (spec/abi-65816.md 9.10): OOCLib's strchr(), compiled for LARGE
** (cc65 --model large), where its pointers are 24 bits, under its far name; libsrc/Makefile takes LARGE's marker
** out. */

#define strchr _fstrchr
#include "../ooclib/functions/string/strchr.c"
