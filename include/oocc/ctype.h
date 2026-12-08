/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's ctype function beyond C, natively (plans/c1e-libc.md, answer 6), through PDCLib's extension
** hook (_PDCLIB_EXTEND_CTYPE_H).
*/
#if __CC65_STD__ >= __CC65_STD_CC65__
int isascii (int c);                    /* 0 to 127 */
#endif
