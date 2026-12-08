/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc: argv for OODOS 2.x programs whose main() takes parameters (the lean
** start, plans/lean-start.md): the command line split into words. It was in
** sys.c, the system layer, which every program then linked; mainargs.s calls
** it, and is linked only for such a main (the compiler's import of
** initmainargs), so a main(void) program carries neither.
*/

/* argv: _oocc_argv the pointers, Words the strings, from the command line
** OODOS gave the program (crt0.s keeps it in _oocc_cmdline): at most 255
** characters, so at most 128 words, and their strings at most 255 bytes and
** their 0s
*/
extern char* _oocc_cmdline;
char*        _oocc_argv[130];
static char  Words[256 + 130];

int _oocc_args (void)
/* Split the command line into argv; argc. argv[0] is "": OODOS doesn't pass
** the program's name. Words are separated by spaces; a double quote starts
** or ends a quoted part, in which a space is kept; the quotes are removed;
** nothing escapes (oodos's hw/future/oocc-programs.md, its owner's answers 1
** and 2). "" is an empty word.
*/
{
    const char* S = _oocc_cmdline;
    char*       W = Words;
    int         Argc = 1;

    *W = 0;
    _oocc_argv[0] = W++;
    for (;;) {
        int Quoted = 0;
        while (*S == ' ') {
            ++S;
        }
        if (*S == 0) {
            break;
        }
        _oocc_argv[Argc++] = W;
        while (*S != 0 && (Quoted || *S != ' ')) {
            if (*S == '"') {
                Quoted = !Quoted;
            } else {
                *W++ = *S;
            }
            ++S;
        }
        *W++ = 0;
    }
    _oocc_argv[Argc] = 0;
    return Argc;
}
