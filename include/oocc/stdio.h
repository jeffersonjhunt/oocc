/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's stdio function beyond C11, natively (plans/c1e-libc.md, answer 6), through OOCLib's extension hook
** (_OOCLIB_EXTEND_STDIO_H). gets() was C89's and C99's; C11 removed it and OOCLib follows C11. cc65 declares it in
** every mode, as here.
*/
char* gets (char* s);
