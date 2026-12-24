/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/*
** oocc issue 174: a program that reads a file by open(), read() and close()
** and prints it by write(), and calls nothing else of the POSIX file calls:
** run.sh checks that its map holds no lseek, unlink, mkdir or rmdir, nor
** stdio's remove.
*/

#include <fcntl.h>
#include <unistd.h>

int main (void)
{
    char buf[16];
    int n;
    int fd = open ("DIR/IN.TXT", O_RDONLY);

    if (fd < 0) {
        return 1;
    }
    n = read (fd, buf, sizeof (buf));
    if (n < 0 || close (fd) != 0) {
        return 2;
    }
    write (1, "DIR/IN.TXT: ", 12);
    write (1, buf, (unsigned) n);
    return 0;
}
