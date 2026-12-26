/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122: designators that name no element or member, and a file-scope compound literal that isn't constant, must
** be refused: an index past an array's end or below 0 would write past the object, and a member's name not found, or
** a designator of the wrong kind, would take another member; an index that makes an array of unknown size larger
** than the largest object (64 KB), or would overflow its count, is refused before it is cut. test/oocc/run.sh
** compiles this and requires one error on each line marked ERR, and no other. */
struct p { int x, y; };
int n;

int e1[4] = { [4] = 1 };                /* ERR */
int e2[4] = { [-1] = 1 };               /* ERR */
int e3[4] = { [n] = 1 };                /* ERR */
struct p e4 = { .nosuch = 1 };          /* ERR */
int e5[2] = { .x = 1 };                 /* ERR */
struct p e6 = { [0] = 1 };              /* ERR */
int* e7 = (int[]){ 1, n };              /* ERR */
struct p e8 = { .x.y = 1 };             /* ERR */
int e9[] = { [40000L] = 1 };            /* ERR */
int e10[] = { [0x7fffffffffffffffLL] = 1 }; /* ERR */
int ok[4] = { [3] = 1, [0] = 2 };
