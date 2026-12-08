/* Altered for oocc by Jefferson J Hunt @ OOE, 2026. */
/* oocc: __OOCC__ is oocc's version as a number, (VER_MAJOR * 0x10000) + (VER_MINOR * 0x100) + VER_PATCH,
 * a byte for each part (src/common/version.c). cc65's __CC65__ is no longer defined.
 */

#include <stdio.h>
#include <stdlib.h>
#include <sys/utsname.h>

#define VER_MAJOR       ((unsigned) ((__OOCC__ >> 16) & 0xff))
#define VER_MINOR       ((unsigned) ((__OOCC__ >> 8) & 0xff))
#define VER_PATCH       ((unsigned) (__OOCC__ & 0xff))

int main(void)
{
#if !defined(__SIM6502__) && !defined(__SIM65C02__) && !defined(__AGAT__)
    struct utsname buf;
    uname (&buf);

    printf("utsname.sysname: %s\n", buf.sysname);
    printf("utsname.nodename: %s\n", buf.nodename);
    printf("utsname.release: %s\n", buf.release);
    printf("utsname.version: %s\n", buf.version);
    printf("utsname.machine: %s\n", buf.machine);
#endif

    printf("__OOCC__ defined as %06lx\n", (unsigned long) __OOCC__);
    printf("compiler version is %u.%u.%u\n", VER_MAJOR, VER_MINOR, VER_PATCH);
    return EXIT_SUCCESS;
}
