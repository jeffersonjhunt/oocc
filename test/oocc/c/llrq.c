/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#123: rq, the long long primary ($22-$29), lives only between a load and its use: never across a call.
** clobi() and clobll() (llrq.s) fill r0-r3 and rq with a pattern before they return, and are called in every
** position where a long long is live in the caller: an operand on either side, an argument among long long
** arguments, both arms of ?:, x += f() and x++ + f(), through a function pointer, and in a variadic call. Run
** in both models, with and without -O, by run.sh. expect: 42 */

#include <stdarg.h>

extern int clobi (void);                /* 3 */
extern long long clobll (void);         /* 0x0000000100000002 */

typedef long long ll;

#define K 0x0000000100000002LL

static volatile ll a = 0x1111222233334444LL;
static int one = 1;
static ll (*fp) (void) = clobll;

static ll three (ll x, ll y, ll z) { return x - y + z; }

static ll vsum (int n, ...)
{
    va_list ap;
    ll t = 0;
    va_start (ap, n);
    while (n--) {
        t ^= va_arg (ap, ll);
    }
    va_end (ap);
    return t;
}

int main (void)
{
    ll x, y;
    ll arr[2];
    int i;

    if (a + clobi () != a + 3) return 1;
    if (clobi () + a != a + 3) return 2;
    if (a + clobll () != a + K) return 3;
    if (clobll () - a != K - a) return 4;
    if ((a ^ clobll ()) != (a ^ K)) return 5;
    if (!(a > clobll ()) || clobll () >= a) return 6;
    if (a << clobi () != a << 3) return 7;
    if (three (a, clobll (), a) != a - K + a) return 8;
    if (three (clobll (), a, clobll ()) != K - a + K) return 9;
    if ((one ? clobll () : a) + a != K + a) return 10;
    if ((one ? a : clobll ()) + a != a + a) return 11;
    if (a + (one ? clobll () : a) != K + a) return 12;
    if (a - (!one ? a : clobll ()) != a - K) return 13;
    x = a;
    x += clobi ();
    if (x != a + 3) return 14;
    x = a;
    x += clobll ();
    if (x != a + K) return 15;
    x = a;
    y = x++ + clobll ();
    if (y != a + K || x != a + 1) return 16;
    x = a;
    y = clobll () + x--;
    if (y != K + a || x != a - 1) return 17;
    if (fp () + a != K + a) return 18;
    if (a - (*fp) () != a - K) return 19;
    if (vsum (3, a, clobll (), (ll) clobi ()) != (a ^ K ^ 3)) return 20;
    if (vsum (2, clobll (), a) != (K ^ a)) return 21;
    i = 0;
    arr[0] = a;
    arr[1] = 5;
    x = arr[i++] + clobll ();
    if (x != a + K || i != 1) return 22;
    if (three (a, arr[--i], clobll ()) != a - a + K || i != 0) return 23;
    return 42;
}
