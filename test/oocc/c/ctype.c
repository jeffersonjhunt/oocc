/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e1): <ctype.h> natively, the "C" locale's classes as ASCII has them (plans/c1e-libc.md, answer 11:
** test/corpus/val's lib_common_ctype checks cc65's own classes for 127 to 255, so it is left out natively, and this
** checks 0 to 255 instead). Each class is written here from ASCII's ranges, not from the library's tables;
** EOF is in no class. Returns 42, or 1 plus the first character found wrong. expect: 42 */
#include <ctype.h>
#include <stdio.h>

static int in (int c, int lo, int hi) { return c >= lo && c <= hi; }

static int check (int c)
{
    int upper = in (c, 'A', 'Z');
    int lower = in (c, 'a', 'z');
    int digit = in (c, '0', '9');
    int alpha = upper || lower;
    int cntrl = in (c, 0, 31) || c == 127;
    int print = in (c, 32, 126);
    int graph = in (c, 33, 126);
    int punct = graph && !alpha && !digit;
    int space = c == ' ' || in (c, '\t', '\r');
    int blank = c == ' ' || c == '\t';
    int xdigit = digit || in (c, 'A', 'F') || in (c, 'a', 'f');

    return !isupper (c) == !upper && !islower (c) == !lower && !isdigit (c) == !digit &&
           !isalpha (c) == !alpha && !isalnum (c) == !(alpha || digit) && !iscntrl (c) == !cntrl &&
           !isprint (c) == !print && !isgraph (c) == !graph && !ispunct (c) == !punct &&
           !isspace (c) == !space && !isblank (c) == !blank && !isxdigit (c) == !xdigit &&
           !isascii (c) == !(c < 128) &&
           toupper (c) == (lower ? c - 'a' + 'A' : c) && tolower (c) == (upper ? c - 'A' + 'a' : c);
}

int main (void)
{
    int c;
    for (c = 0; c < 256; ++c) {
        if (!check (c)) {
            return 1 + c;
        }
    }
    if (isalpha (EOF) || isprint (EOF) || iscntrl (EOF) || toupper (EOF) != EOF) {
        return 1;
    }
    return 42;
}
