/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185: import_once.m's header, with no include guard: read twice, its struct and its initialised object would be
** defined twice, each an error. */

struct once { int n; };
int once_count = 1;
