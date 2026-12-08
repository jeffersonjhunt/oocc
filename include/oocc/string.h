/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: cc65's string functions beyond C, natively (plans/c1e-libc.md, answer 6). OOCLib's string.h includes
** this file through its extension hook (_OOCLIB_EXTEND_STRING_H, set in _OOCLIB_config.h). As in cc65's
** string.h, they are declared only in cc65's own mode, not under --standard c89 or c99.
*/
/* cc65's internal name for bzero(), declared in every mode, as cc65 does */
void* __bzero (void* ptr, size_t n);

#if __OOCC_STD__ == __OOCC_STD_CC65__
void bzero (void* ptr, size_t n);                               /* BSD */
char* strdup (const char* s);                                   /* SYSV/BSD */
char* strndup (const char* s, size_t maxlen);                   /* SYSV/BSD */
int stricmp (const char* s1, const char* s2);                   /* DOS/Windows */
int strcasecmp (const char* s1, const char* s2);                /* the same, Unix */
int strnicmp (const char* s1, const char* s2, size_t count);    /* DOS/Windows */
int strncasecmp (const char* s1, const char* s2, size_t count); /* the same, Unix */
char* strcasestr (const char* str, const char* substr);
size_t strnlen (const char* s, size_t maxlen);                  /* POSIX.1-2008 */
char* stpcpy (char* dest, const char* src);
#endif
