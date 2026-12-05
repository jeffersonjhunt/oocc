/*****************************************************************************/
/*                                                                           */
/*                                 stdarg.h                                  */
/*                                                                           */
/*          oocc: variable arguments for the native 65816 back end           */
/*                                                                           */
/*  spec/abi-65816.md section 3: a variadic function takes every argument   */
/*  on the stack, the first nearest S, each in a slot of 2 bytes (char,     */
/*  int, data pointers) or 4 (long, function pointers); the next argument   */
/*  is at the higher address. va_list points at the next one; the stack is  */
/*  in bank 0, so a 16-bit pointer reaches it.                              */
/*                                                                           */
/*  Altered from cc65's include/stdarg.h (zlib licence; this is an altered  */
/*  version, as LICENSE requires it be marked).                             */
/*                                                                           */
/*****************************************************************************/



#ifndef _STDARG_H
#define _STDARG_H



typedef unsigned char* va_list;

/* An argument's slot: its size rounded up to a whole word */
#define __va_slot(type)         ((sizeof (type) + 1) & ~1)

#define va_start(ap, fix)       ((ap) = (va_list) &(fix) + __va_slot (fix))
#define va_arg(ap, type)        (*(type*) (((ap) += __va_slot (type)) - __va_slot (type)))
#if __CC65_STD__ >= __CC65_STD_C99__
#define va_copy(dest, src)      ((dest) = (src))
#endif
#define va_end(ap)



/* End of stdarg.h */
#endif
