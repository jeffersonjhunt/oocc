# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc on the OO-2, a study (plans/oocc-on-oo2.md): write a C file of N similar functions, for links and
# assemblies of a chosen size that need only the freestanding library (test/oocc/free's entry.s, assembled with
# -D __OOCC_LARGE__=1, and free-large.cfg).
# Usage: python3 gen.py N > gN.c
import sys
n = int(sys.argv[1])
print("#include <string.h>\nstatic char buf[256];\nstatic unsigned long acc;")
for i in range(n):
    print(f"""static unsigned f{i} (unsigned x, const char* s)
{{
    unsigned i, r = {i};
    for (i = 0; i < x; ++i) {{
        r = r * 3 + (unsigned char) s[i & 7];
        if (r & 1) acc += r; else acc -= {i} + i;
    }}
    strcpy (buf, s);
    return r ^ (unsigned) strlen (buf) ^ (unsigned) acc;
}}""")
print("int test_main (void)\n{\n    unsigned r = 0;")
for i in range(n):
    print(f"    r += f{i} ({i % 13}, \"abcdefgh\");")
print("    return r == 12345;\n}\nvoid test_irq (void) { }")
