/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#122: designated initializers and compound literals are C99's: --standard c89 must refuse each, one error on
** each line marked ERR, and --standard c99 and the default must compile the file with no message. */
struct p { int x, y; };

struct p a = { .y = 2 };                /* ERR */
int b[4] = { [2] = 5 };                 /* ERR */
int* c = (int[]){ 1, 2 };               /* ERR */

int f (void)
{
    return ((struct p){ 1, 2 }).y;      /* ERR */
}
