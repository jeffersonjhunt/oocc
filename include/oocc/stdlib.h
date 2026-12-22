/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's stdlib functions beyond C, natively (plans/c1e-libc.md, answer 6), through OOCLib's extension
** hook (_OOCLIB_EXTEND_STDLIB_H). posix_memalign is POSIX's; the heap's figures are cc65's.
*/
#if __OOCC_STD__ == __OOCC_STD_CC65__
int posix_memalign (void** memptr, size_t alignment, size_t size);
/* The bytes free on the heap in all, and the largest block malloc() can give now */
size_t __heapmemavail (void);
size_t __heapmaxavail (void);
#define _heapmemavail __heapmemavail
#define _heapmaxavail __heapmaxavail
/* POSIX's, built for OODOS 2.x (oodos.lib; libsrc/oodos/realpath.c): path as
** a full path, NAME:/a/b, into resolved (512 bytes), or malloc()'s if it is 0
*/
char* realpath (const char* path, char* resolved);
/* POSIX's, built for OODOS 2.x (oodos.lib; libsrc/oodos/setenv.c, from OODOS
** 2.14): a variable of the program's environment set (overwrite 0 keeps one
** that is set) or removed; its children get a copy. 0, or -1 and errno
*/
int setenv (const char* name, const char* value, int overwrite);
int unsetenv (const char* name);
#endif
