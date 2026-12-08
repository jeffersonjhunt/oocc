/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc, the upstream fixes (plans/upstream-three.md): strnlen_s(), C11 K.3.7.4.4, which PDCLib's string.h declares
** but PDCLib defined nowhere (UPSTREAM-BUGS.md), so a call didn't link. A null pointer gives 0; no null character
** among the first maxsize characters gives maxsize; else the length. Each check returns its own number; all
** pass: 42. Seen to fail against the library before the fix, both models, plain and -O: "Unresolved external".
** expect: 42 */
#define __STDC_WANT_LIB_EXT1__ 1
#include <string.h>

static const char abc[] = "abc";
static const char unterminated[4] = { 'w', 'x', 'y', 'z' };
static char *volatile nullp;

int main(void)
{
    if (strnlen_s(nullp, 10) != 0 || strnlen_s(NULL, 0) != 0) return 1;
    if (strnlen_s(unterminated, 4) != 4 || strnlen_s(abc, 2) != 2 || strnlen_s(abc, 0) != 0) return 2;
    if (strnlen_s(abc, 3) != 3 || strnlen_s(abc, 4) != 3 || strnlen_s(abc, 65535u) != 3) return 3;
    if (strnlen_s("", 1) != 0) return 4;
    return 42;
}
