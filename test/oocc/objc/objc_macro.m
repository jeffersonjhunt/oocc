/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185: __OBJC__ is 1 in Objective-C mode (this file, compiled with -DEXPECT=1, and this file copied to
** objc_macro.c with --objc) and not defined in C (objc_macro.c without --objc, -DEXPECT=0): Objective-C mode leaking
** into C, or missing from a .m file or with --objc, stops the compile with the #error. */

#ifdef __OBJC__
#if __OBJC__ != 1
#error "__OBJC__ is defined, but not as 1"
#endif
#define GOT 1
#else
#define GOT 0
#endif

#if GOT != EXPECT
#error "__OBJC__ is wrong for this file's mode"
#endif

int objc_mode = GOT;
