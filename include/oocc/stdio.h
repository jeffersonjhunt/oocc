/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's stdio function beyond C11, natively (plans/c1e-libc.md, answer 6), through OOCLib's extension hook
** (_OOCLIB_EXTEND_STDIO_H). gets() was C89's and C99's; C11 removed it and OOCLib follows C11. cc65 declares it in
** every mode, as here. fileno() is POSIX's (oocc#174), declared in cc65's own mode, not under --standard c89 or c99.
*/
char* gets (char* s);

#if __OOCC_STD__ == __OOCC_STD_CC65__
/* A stream's descriptor: stdin, stdout and stderr 0, 1 and 2; under OODOS a file's is the one read(), write(),
** lseek() and close() take (doc/oodos.md)
*/
int fileno (FILE* stream);
#endif
