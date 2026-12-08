/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc C1(e2): main's arguments, from run816 through its mailbox (crt0.s, sys/sys.c's _oocc_args): argv[0] the
** image's name, then the words after it, argv[argc] a null pointer. expect: 42 args: one -two 3 */
#include <string.h>

int main(int argc, char** argv)
{
    size_t n;

    if (argc != 4) return 1;
    n = strlen(argv[0]);
    if (n < 4 || strcmp(argv[0] + n - 4, ".bin") != 0) return 2;
    if (strcmp(argv[1], "one") != 0 || strcmp(argv[2], "-two") != 0 || strcmp(argv[3], "3") != 0) return 3;
    if (argv[argc] != 0) return 4;
    return 42;
}
