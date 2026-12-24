/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 174: a program that calls only write(): run.sh checks that its
** map holds none of the other POSIX file calls (open's flags, read, lseek,
** close, unlink, mkdir, rmdir).
*/

#include <unistd.h>

int main (void)
{
    return write (1, "write alone\n", 12) == 12 ? 0 : 1;
}
