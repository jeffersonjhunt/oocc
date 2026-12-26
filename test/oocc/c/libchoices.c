/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): the native library's choices where it differs from PDCLib's or C leaves one open, as cc65 makes
** them (plans/c1e-libc.md, answer 6 and review round 1): EXIT_FAILURE is 1; wchar_t is char, as cc65's L"..."
** is a char array; the case-blind compares fold to upper case, so "_" sorts after "a"; in a program that passes no
** long long (or pointer to one) to a variadic function, nor a literal format with ll (which link the 64-bit
** conversions, oocc#216), "%lld" is a bad conversion that printf prints as it stands and scanf stops at; and
** snprintf ends output cut short in plain text with a null character; and "%hhd" converts through signed char,
** though char is unsigned here.
** expect: 42 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main (void)
{
    wchar_t ws[] = L"ab";
    char b[16];
    int n = 0;
    /* not literals at the calls, which would link the conversions (oocc#216, review R216-2) */
    const char *pfmt = "A%lldB", *sfmt = "%lld %d";

    if (EXIT_FAILURE != 1) return 1;
    if (sizeof (wchar_t) != 1 || sizeof ws != 3 || ws[1] != 'b') return 2;
    if (strcasecmp ("_", "a") <= 0 || strncasecmp ("[x", "Ax", 2) <= 0) return 3;
    if (strcasecmp ("HeLLo", "hEllO") != 0 || stricmp ("b", "A") <= 0) return 4;
    if (sprintf (b, pfmt, 1L) != 6 || strcmp (b, "A%lldB") != 0) return 5;
    if (sscanf ("12 34", sfmt, (long*) b, &n) != 0 || n != 0) return 6;
    memset (b, 'x', sizeof b);
    if (snprintf (b, 4, "%dabcdef", 1) != 7 || strcmp (b, "1ab") != 0 || b[4] != 'x') return 7;
    if (sprintf (b, "%hhd %hhd %hhu", -1, 200, -1) != 10 || strcmp (b, "-1 -56 255") != 0) return 8;
    return 42;
}
