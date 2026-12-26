/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123: what long long warns of, on each line marked WARN and on no other, under --standard c89: long long
** itself (C99's, not C89's), and LLONG_MIN / -1 folded, in code and in #if. And (design revision 3's T4) the
** wrap of a constant at its own width: 0x7FFF + 1 warns; a long long constant cut into an int warns with
** const-overflow on, and not when the cut is a cast. (0x7FFFFFFFL + 1 isn't here: it doesn't warn yet, R2-13, and
** a test that it doesn't would fail the day it does: code review CR-4.) */

#define MIN (-0x7FFFFFFFFFFFFFFF - 1)

long long a;                                    /* WARN */
unsigned long long b = 1ULL;                    /* WARN */
long c = MIN / -1 > 0;                          /* WARN */
long d = MIN % -1;
#if MIN / -1 < 0                                /* WARN */
long e;
#endif
long f = 0x7FFFFFFFFFFFFFFF / -1 < 0;
int wrap16 = 0x7FFF + 1;                        /* WARN */
#pragma warn (const-overflow, push, on)
int cut = 0x100000000LL;                        /* WARN */
int cast = (int) 0x100000000LL;
#pragma warn (const-overflow, pop)
