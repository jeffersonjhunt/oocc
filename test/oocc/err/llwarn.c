/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123: what long long warns of, on each line marked WARN and on no other, under --standard c89: long long
** itself (C99's, not C89's), and LLONG_MIN / -1 folded, in code and in #if. */

#define MIN (-0x7FFFFFFFFFFFFFFF - 1)

long long a;                                    /* WARN */
unsigned long long b = 1ULL;                    /* WARN */
long c = MIN / -1 > 0;                          /* WARN */
long d = MIN % -1;
#if MIN / -1 < 0                                /* WARN */
long e;
#endif
long f = 0x7FFFFFFFFFFFFFFF / -1 < 0;
