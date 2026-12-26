/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122 (review R122-2): a floating-point initializer is still refused, as before initializers were held in an
** image: compiling stops on the line marked ERR with "Floating point type is currently unsupported", and writes no
** output. Held, it was written as zeros. test/oocc/run.sh compiles this. */
int before = 1;
float f = 1.5;                          /* ERR */
float g[2] = { 2.0, 3 };
