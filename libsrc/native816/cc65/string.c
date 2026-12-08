/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's string functions beyond C (include/native816/oocc/string.h), natively, in C. The case-blind
** comparisons fold to upper case, as cc65's do (libsrc/common/stricmp.s and strnicmp.s), and give the difference
** of the first folded bytes that differ; so "_" sorts before "a", as on the 6502 (POSIX folds to lower case).
*/
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void* __bzero (void* ptr, size_t n)
{
    return memset (ptr, 0, n);
}

void bzero (void* ptr, size_t n)
{
    memset (ptr, 0, n);
}

size_t strnlen (const char* s, size_t maxlen)
{
    size_t n = 0;
    while (n < maxlen && s[n] != '\0') {
        ++n;
    }
    return n;
}

char* strndup (const char* s, size_t maxlen)
{
    size_t n = strnlen (s, maxlen);
    char*  d = malloc (n + 1);
    if (d != 0) {
        memcpy (d, s, n);
        d[n] = '\0';
    }
    return d;
}

char* strdup (const char* s)
{
    return strndup (s, (size_t) -1);
}

char* stpcpy (char* dest, const char* src)
{
    while ((*dest = *src++) != '\0') {
        ++dest;
    }
    return dest;
}

int strncasecmp (const char* s1, const char* s2, size_t count)
{
    int c1, c2;
    while (count-- > 0) {
        c1 = toupper ((unsigned char) *s1++);
        c2 = toupper ((unsigned char) *s2++);
        if (c1 != c2 || c1 == '\0') {
            return c1 - c2;
        }
    }
    return 0;
}

int strnicmp (const char* s1, const char* s2, size_t count)
{
    return strncasecmp (s1, s2, count);
}

int strcasecmp (const char* s1, const char* s2)
{
    return strncasecmp (s1, s2, (size_t) -1);
}

int stricmp (const char* s1, const char* s2)
{
    return strncasecmp (s1, s2, (size_t) -1);
}

char* strcasestr (const char* str, const char* substr)
{
    size_t n = strlen (substr);
    for (;; ++str) {
        if (strncasecmp (str, substr, n) == 0) {
            return (char*) str;
        }
        if (*str == '\0') {
            return 0;
        }
    }
}
