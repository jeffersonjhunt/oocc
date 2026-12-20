/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc (oocc issue 140): the OO-AP, the OO-2's math card, from C under OODOS
** 2.x, for programs built with cl65 -t oodos (doc/oodos.md, "The OO-AP").
** OODOS's group $15 gives the card to one program at a time; while it holds
** it, this library drives the card's scalar registers itself, one command an
** operation, with no system call per operation and no float from the
** compiler.
**
** A value is a uint32_t holding a number's bits in the library's format:
** IEEE single (OOAP_FMT_IEEE32, little-endian, as a float's bits) unless
** ooap_format() chose another 4-byte format. The card takes it in C's mode,
** nearest-even rounding with every result rounded to 24 bits (CONTROL's ROUND
** and SINGLE). IEEE single is the card's storage format, not IEEE arithmetic:
** no infinities, NaNs or denormals; a result past the card's range saturates
** to the largest value with OVF, and one below it flushes to 0 with UNF.
**
** The card's names (OOAP_FMT_*, OOAP_EC_*, OOAP_C_*) are ooap's own header's,
** include/ooap/ooap.h, vendored from ooap at util/run816/ooap.pin.
*/

#ifndef _OOAP_H
#define _OOAP_H

#include <stdint.h>
#include <ooap/ooap.h>

/* Taking the card and giving it back */
unsigned ooap_open (void);
/* Take the card, cleared, in C's mode, the library's format IEEE single: 0,
** or OODOS's error: E_NODEV (no OO-AP fitted, or one OODOS doesn't drive),
** E_BUSY (another program holds it, or this one already does), E_IO (the card
** failed OODOS's check), E_NOFUNC (an OODOS without group $15)
*/

void ooap_require (void);
/* ooap_open(), or for a program that can't go on without the card, its
** message on stderr and exit(EXIT_FAILURE): "OO-AP in use" for E_BUSY, "OO-AP
** required" for any other failure
*/

unsigned ooap_close (void);
/* Give the card back, reset and cleared: 0, or OODOS's error (E_NOTFOUND: no
** one holds it; E_BUSY: another program does). A program that ends holding
** it gives it back as it ends, however it ends.
*/

unsigned ooap_format (unsigned fmt);
/* The library's format for its values from now on: OOAP_FMT_IEEE32 (the
** default), OOAP_FMT_MBF32 (GW-BASIC's single), OOAP_FMT_INT32 or
** OOAP_FMT_FIXED (16.16): 0, or E_BADARG for any other, the format kept
*/

/* What the last operation said: its ERRCODE, the command's bits ORed with
** those of the store of its result (OOAP_EC_OVF, _UNF, _DZ, _OPERR, ...), as
** ooap's test vectors give them. For a two-operand operation (add, subtract,
** multiply, divide, compare, atan2) the load of the first operand isn't in
** it: an IEEE infinity or NaN as the first operand loads as the largest value
** or 0 without OPERR, where as the second it sets OPERR. A conversion's,
** ooap_fromlong's, ooap_tolong's and ooap_ftoa's load is the operation, and in
** it.
*/
extern unsigned char ooap_errcode;

/* Arithmetic */
uint32_t ooap_add (uint32_t a, uint32_t b);     /* a + b */
uint32_t ooap_sub (uint32_t a, uint32_t b);     /* a - b */
uint32_t ooap_mul (uint32_t a, uint32_t b);     /* a * b */
uint32_t ooap_div (uint32_t a, uint32_t b);     /* a / b; b 0: DZ, and the largest value of a's sign */
int ooap_cmp (uint32_t a, uint32_t b);          /* -1, 0 or 1 as a is less than, equal to or greater than b */
uint32_t ooap_sqrt (uint32_t x);                /* x < 0: OPERR, and 0 */
uint32_t ooap_floor (uint32_t x);
uint32_t ooap_trunc (uint32_t x);               /* toward 0 */

/* The transcendentals: within 1 ulp of the true value (tan within 2 where
** |cos x| < 2^-8), the same bits on every OO-AP
*/
uint32_t ooap_sin (uint32_t x);
uint32_t ooap_cos (uint32_t x);
uint32_t ooap_tan (uint32_t x);
uint32_t ooap_atan (uint32_t x);
uint32_t ooap_atan2 (uint32_t y, uint32_t x, uint32_t* r);
/* atan2(y, x), and in *r (if r isn't 0) the magnitude, sqrt(x*x + y*y) */
uint32_t ooap_exp (uint32_t x);
uint32_t ooap_log (uint32_t x);                 /* the natural log; x <= 0: OPERR */

/* Conversions */
void ooap_convert (void* to, unsigned tofmt, const void* from, unsigned fromfmt);
/* The number at from, in fromfmt, into to, in tofmt: any of the card's
** formats (OOAP_FMT_MBF40 ... OOAP_FMT_MBF64), each its own size (1 to 8
** bytes). Rounded by the mode to 24 bits; an integer or FIXED result
** truncated toward 0 and saturated, with OPERR, when out of range
*/
uint32_t ooap_fromlong (long n);                /* n as a value */
long ooap_tolong (uint32_t x);                  /* x truncated toward 0, saturated with OPERR */

/* Text, as GW-BASIC's STR$ and VAL read and write a single */
void ooap_ftoa (uint32_t x, char* text);
/* x's digits into text, NUL-terminated: 32 bytes at most, the NUL included */
uint32_t ooap_atof (const char* text);
/* The number text starts with (its first 31 characters at most), as VAL
** reads it: 0 if none
*/

#endif
