/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#185 (R239-3): import_once.m's second header, with no include guard, #included and then #imported: the #import
** must find it read already, or its struct and its object are defined twice, each an error. */

struct once2 { int n; };
int once2_count = 2;
