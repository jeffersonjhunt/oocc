/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc: POSIX's fileno() (include/oocc/stdio.h; oocc#174): a stream's descriptor, the handle its system layer gave
** it. stdin, stdout and stderr are 0, 1 and 2; under OODOS a file's is OODOS's handle plus 2, the descriptor
** read(), write(), lseek() and close() take (libsrc/oodos).
*/
#include <stdio.h>

int fileno (FILE* stream)
{
    return stream->handle;
}
