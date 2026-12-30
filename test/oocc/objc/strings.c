/* oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE). */
/* oocc#189: strings.m's twin for the host's build: each of its checks' values worked out by the C library from the
** same bytes (strlen, strcmp, strncmp, memcmp), not by a string class, so that strings.m's NSString agrees with C;
** what C has no way to say (a class, a hash, the heap, a record's address) is the value the check wants. */

#include <string.h>
#include "objctest.h"
#include "ns.h"

static int sgn (int c)
{
    return c < 0? -1 : c > 0;
}

static int prefix (const char *s, const char *p)
{
    return strlen (p) <= strlen (s) && strncmp (s, p, strlen (p)) == 0;
}

static int suffix (const char *s, const char *p)
{
    return strlen (p) <= strlen (s) && strcmp (s + strlen (s) - strlen (p), p) == 0;
}

void strings (void)
{
    const char *hw = "hello, world";
    const unsigned char *hi = (const unsigned char *) "\x80\xff";
    char m[100];
    int i;

    /* objc/strings */
    check (168, (int) strlen ("abc"), 3);
    check (169, (int) strlen (""), 0);
    check (170, (int) strlen (hw), 12);
    check (171, (unsigned char) hw[0] * 256 + (unsigned char) hw[11], 'h' * 256 + 'd');
    check (172, hi[1], 255);
    check (173, sgn (strcmp ("abc", "abd")), -1);
    check (174, sgn (strcmp ("abd", "abc")), 1);
    check (175, sgn (strcmp ("abc", "abc")), 0);
    check (176, sgn (strcmp ("ab", "abc")) * 10 + sgn (strcmp ("abc", "ab")), -9);
    check (177, sgn (strcmp ("\x80", "a")), 1);
    check (178, sgn (strcmp ("", "a")) * 10 + sgn (strcmp ("", "")), -10);
    check (179, prefix (hw, "hello") * 1000 + prefix (hw, "") * 100 + prefix (hw, "hello, world!!") * 10 +
                prefix (hw, "world"), 1100);
    check (180, suffix (hw, "world") * 1000 + suffix (hw, "") * 100 + suffix (hw, "0hello, world") * 10 +
                suffix (hw, "hello"), 1100);
    check (181, (strcmp ("hello, world", hw) == 0) * 1000 + (strcmp ("hello, worle", hw) == 0) * 100 +
                (strcmp ("", "") == 0), 1001);
    check (182, strcmp (hw + 7, "world") == 0 && strlen (hw + 7) == 5, 1);
    check (183, (int) strlen (hw + 12) * 10 + (strcmp (hw + 0, hw) == 0), 1);
    check (184, strncmp (hw, "hello", 5) == 0 && strncmp (hw, hw, 12) == 0, 1);
    check (185, strcmp ("abc", "abc") == 0 && strcmp ("", "") == 0, 1);
    check (186, 10, 10);

    /* objc/string_equal_hash */
    check (187, 1, 1);
    check (188, 111, 111);
    check (189, 0, 0);

    /* objc/mutable_append */
    m[0] = '\0';
    for (i = 0; i < 40; ++i) {
        strcat (m, "ab");
    }
    check (190, (int) strlen (m), 80);
    check (191, strncmp (m, "abababababababababababababababababababab", 40) == 0 &&
                strcmp (m + 40, "abababababababababababababababababababab") == 0, 1);
    strcpy (m, "abc");
    for (i = 0; i < 4; ++i) {
        size_t n = strlen (m);
        memcpy (m + n, m, n);
        m[2 * n] = '\0';
    }
    check (192, (int) strlen (m), 48);
    check (193, strcmp (m, "abcabcabcabcabcabcabcabcabcabcabcabcabcabcabcabc") == 0, 1);
    strcat (m, "");
    strcat (m, "!");
    check (194, strlen (m) == 49 && m[48] == '!', 1);

    /* objc/string_heap */
    check (195, 1, 1);
    check (196, 10 + (strlen ("kept") == 4), 11);

    /* objc/literal_record */
    check (197, 1, 1);
    check (198, 1, 1);

    /* objc/literal_shared */
    check (199, 1, 1);
    check (200, (strcmp ("same", "sam") != 0) * 1000 + 100 + (sizeof "a\0b" - 1 == 3) * 10 + ("a\0b"[2] == 'b'), 1111);
    check (201, (strcmp ("ab" "cd", "abcd") == 0) * 11, 11);
    check (202, sizeof "\t\x41\101" - 1 == 3, 1);
    check (203, 11, 11);

    /* objc/literal_modules */
    check (207, strcmp ("other", "other") == 0 && strlen ("other") == 5, 1);

    /* objc/description */
    check (204, 1, 1);
    check (205, 11, 11);
    check (206, 11, 11);
}
