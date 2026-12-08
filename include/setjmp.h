/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: <setjmp.h> for the native 65816 back end (spec/abi-65816.md);
** setjmp() and longjmp() are in libsrc/native816/setjmp.s.
*/

#ifndef _SETJMP_H
#define _SETJMP_H



/* S at the call to setjmp, its return address (3 bytes in 4), D, and r4-r7
** (callee-saved, spec/abi-65816.md section 5: 16 bytes). 24 bytes, from 8:
** code built against the old 8-byte jmp_buf must be rebuilt.
*/
typedef unsigned jmp_buf [12];



int __setjmp (jmp_buf buf);
#define setjmp  __setjmp         /* ISO insists on a macro */
void longjmp (jmp_buf buf, int retval) __attribute__((noreturn));



/* End of setjmp.h */
#endif
