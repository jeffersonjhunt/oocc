/* oocc C1(e1): main's arguments from crt0 (libsrc/native816/crt0.s): argc 0 in A, argv stacked, and argv[argc]
** a null pointer, as C requires. The 6502's initmainargs isn't imported natively. expect: 42 */
int main(int argc, char** argv)
{
    if (argc != 0) return 1;
    if (argv == 0) return 2;
    if (argv[argc] != 0) return 3;
    return 42;
}
