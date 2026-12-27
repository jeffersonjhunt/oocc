/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185 (R239-1): import_once.m's third header, with no include guard, #imported as "import_once3.h" and then as
** <import_once3.h>, found by -I under another spelling of its folder (or, in C, through a link to it): the second
** #import must know it for the same file, or its struct and its object are defined twice, each an error. */

struct once3 { int n; };
int once3_count = 3;
