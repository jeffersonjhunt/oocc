/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123: what long long refuses, an error on each line marked ERR and on no other: a fourth long, the
** suffix lL (mixed case), a constant over 64 bits, a long long bit-field, an enumerator outside long's and
** unsigned long's range, and an array dimension past long's (design revision 3's T4: refused on every host
** before it is cut into a long, where CC65.816's long would have cut it). */

long long long a;                               /* ERR */
long long b = 1lL;                              /* ERR */
unsigned long long c = 0x10000000000000000;     /* ERR */
struct s { long long f : 3; int g; };           /* ERR */
enum e1 { E1 = 0x100000000LL };                 /* ERR */
enum e2 { E2 = -0x80000001LL };                 /* ERR */
enum e3 { E3 = 0xFFFFFFFFLL };
enum e4 { E4 = -0x80000000LL };
long int long d;
int long long e;
unsigned long long int f = 18446744073709551615ULL;
long long g = 9223372036854775807;
char big1[0x80000000LL];                        /* ERR */
char big2[0x100000000LL];                       /* ERR */
