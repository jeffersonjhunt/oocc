/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc 1.5: <far.h>'s _fstrcat() for SMALL and MEDIUM (spec/abi-65816.md 9.10): OOCLib's strcat(), compiled for LARGE
** (cc65 --model large), where its pointers are 24 bits, under its far name; libsrc/Makefile takes LARGE's marker
** out. */

#define strcat _fstrcat
#include "../ooclib/functions/string/strcat.c"
