/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's stdlib functions beyond C, natively (plans/c1e-libc.md, answer 6), through PDCLib's extension
** hook (_OOCLIB_EXTEND_STDLIB_H). posix_memalign is POSIX's; the heap's figures are cc65's.
*/
#if __OOCC_STD__ == __OOCC_STD_CC65__
int posix_memalign (void** memptr, size_t alignment, size_t size);
/* The bytes free on the heap in all, and the largest block malloc() can give now */
size_t __heapmemavail (void);
size_t __heapmaxavail (void);
#define _heapmemavail __heapmemavail
#define _heapmaxavail __heapmaxavail
#endif
