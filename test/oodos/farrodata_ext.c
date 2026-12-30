/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#265: farrodata.c's extern const objects, defined in another file, as the compiler's own modules share
** theirs: compiled with --far-rodata too, so they are in FARRODATA. */
const int ext_tab[6] = { 5, 10, 15, 20, 25, 30 };
const long ext_long = -123456789L;
