/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#216 (design D5, section 5's "linking nothing new"): printf, scanf and strtol in 32 bits, and no long long
** passed to a variadic function: test/oocc/run.sh links it with a map, which must name no 64-bit module (printf's and
** scanf's conversions, strtoll's, the 64-bit helpers). Built with -DLLVALUE, a long long passed to printf, the map
** must name printf's conversions; with -DLLPOINTER, a pointer to one passed to sscanf, scanf's: the compiler's
** import, which this guards both ways. Its 32-bit results are checked too. With -DLLVOIDPTR, a long long's address
** passed to sscanf as a void *, and -DLLVFORMAT, "%lld" given to a printf-like function of a va_list, a format
** attribute's with no arguments of its own (review R216-2): neither passes the type, so the import must come from the
** literal format's ll, scanf's and printf's in turn; without it scanf stops there and printf prints "%lld" as it
** stands. expect: 0 */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#ifdef LLVFORMAT
static char vbuf[40];
static int vsay (const char *fmt, va_list ap) __attribute__ ((format (printf, 1, 0)));
static int vsay (const char *fmt, va_list ap)
{
    return vsprintf (vbuf, fmt, ap);
}
int say (int n, ...)
{
    va_list ap;
    int r;
    va_start (ap, n);
    r = vsay ("%lld", ap);
    va_end (ap);
    return r;
}
#endif

int main (void)
{
    char buf[40];
    long l = 0;
    int n = 0;

    sprintf (buf, "%ld %lu %d", -2147483647L - 1, 4294967295UL, -5);
    if (sscanf (buf, "%ld %*lu %d", &l, &n) != 2 || l != -2147483647L - 1 || n != -5) return 1;
    if (strtol ("-123456789", NULL, 10) != -123456789L || atol ("77") != 77) return 2;
#ifdef LLVALUE
    sprintf (buf, "%lld", 12345678901LL);
#endif
#ifdef LLVOIDPTR
    {
        long long ll;
        sscanf ("1", "%lld", (void *) &ll);
    }
#endif
#ifdef LLPOINTER
    {
        long long ll;
        sscanf ("1", "%lld", &ll);
    }
#endif
    return 0;
}
