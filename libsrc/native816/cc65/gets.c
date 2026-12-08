/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: gets() (include/native816/oocc/stdio.h), as C99 had it (7.19.7.7) and cc65 has it: a line from stdin
** into s, its newline dropped; NULL at the end of the file before any character, or on a read error.
*/
#include <stdio.h>

char* gets (char* s)
{
    char* p = s;
    int   c;

    while ((c = getchar ()) != EOF && c != '\n') {
        *p++ = (char) c;
    }
    if (c == EOF && (p == s || ferror (stdin))) {
        return 0;
    }
    *p = '\0';
    return s;
}
