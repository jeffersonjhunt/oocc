#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""oocc#123: writes test/oocc/c/llongtable.c, a table-driven test of the native back end's 64-bit (long long)
operations, as long_table.py does for 32 bits.

Python computes every expected value (C's semantics: two's complement, 64 bits), so no expected value is written
by hand. The generated file is committed and the gate needs no Python; rerun this when the values change:
python3 test/oocc/gen/llong_table.py > test/oocc/c/llongtable.c, and with the argument fold for
test/oocc/c/llongfold.c, and with mul for test/oocc/c/llongmul.c (three programs, for MEDIUM's 64 KB of data)

Checked, over every pair of VALUES: + - & | ^ and the ten compares (six signed, four unsigned), and += -= |=.
Over every value: each shift by each of COUNTS, with the count a variable and a constant; - ~ !, a test of its
truth, and the conversions to and from char, signed char, unsigned char, short, int, unsigned, long and unsigned
long. Over every value and each of CONSTS: the operators with a constant right operand, which the compiler
generates differently. In llongfold.c, over every pair of FOLDED: + - ^ * / % and the compares folded by the
compiler, as static initialisers, against the host's values and the same operations at run time; and
MIXEDTYPES' operands of mixed signedness under / % and the compares, folded in their common type (design
revision 3, R2-2). In llongmul.c
(stage 2), over every pair of VALUES: * and the signed and unsigned / and %, and *= /= %=; over every value and
each of MULCONSTS (powers of two among them, which the code generator turns into shifts and masks): the same
with a constant right operand. A divisor of 0, and INT64_MIN / -1 signed, are left out: C leaves them undefined.
"""

import sys

M = 1 << 64

# 0, 1, -1 (UINT64_MAX), 2, 7, -7, INT64_MIN and INT64_MAX, 2^k and 2^k-1 for k = 15, 16, 31, 32, 47 and 48, a
# carry or borrow across each 16-bit word, and 0x123456789ABCDEF0 and its negation
VALUES = [0, 1, -1, 2, 7, -7, -0x8000000000000000, 0x7FFFFFFFFFFFFFFF] + \
         [x for k in (15, 16, 31, 32, 47, 48) for x in (1 << k, (1 << k) - 1)] + \
         [0x0000FFFF0000FFFF, 0xFFFF0000FFFF0000, 0x123456789ABCDEF0, -0x123456789ABCDEF0]
COUNTS = [0, 1, 3, 4, 7, 8, 15, 16, 17, 31, 32, 33, 47, 48, 63]
# The constants: equal pairs with VALUES, and INT64_MAX and UINT64_MAX (D123-14)
CONSTS = [0, 1, -1, 7, 0xFFFF, 0x10000, 0x100000000, -0x100000000, 0x123456789ABCDEF0, -0x8000000000000000,
          0x7FFFFFFFFFFFFFFF, 0x0000FFFF00000000]
# The pairs also folded by the compiler, as static initialisers: every pair of these
FOLDED = [0, 1, -1, 7, -0x8000000000000000, 0x7FFFFFFFFFFFFFFF, 0xFFFFFFFF, 0x100000000, 0x0000FFFF0000FFFF,
          -0x123456789ABCDEF0]

# The constant right operands of * / %: powers of two (shifts and masks), and others (the helpers)
MULCONSTS = [1, 2, 16, 0x10000, 0x100000000, 1 << 63, 7, 10, -7, -1, 0xFFFFFFFF, 0x100000001, 0x123456789ABCDEF0]

# R2-2's mixed signedness, folded: each (C type, bits, signed) with two values; every pair of a signed and an
# unsigned operand, in both orders, under MIXEDOPS. C converts both to the common type first: the wider one, or
# the unsigned one of equal width.
MIXEDTYPES = [("int", 16, True, [-1, -7]), ("unsigned", 16, False, [0xFFFF, 2]),
              ("long", 32, True, [-1, -7]), ("unsigned long", 32, False, [0xFFFFFFFF, 2]),
              ("long long", 64, True, [-1, -7]), ("unsigned long long", 64, False, [0xFFFFFFFF, 2])]
MIXEDOPS = ["/", "%", "==", "!=", "<", "<=", ">", ">="]
SUFFIX = {"int": "", "unsigned": "U", "long": "L", "unsigned long": "UL", "long long": "LL",
          "unsigned long long": "ULL"}


def u(x):
    return x % M


def s(x):
    x = u(x)
    return x - M if x >> 63 else x


def ull(x):
    return "0x%016XULL" % u(x)


def lit(x):
    """x as a C constant of type long long, written so that cc65 reads it exactly"""
    return "(long long) %s" % ull(x)


def sx(x, bits):
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >> (bits - 1) else x


def sdiv(a, b):
    """C's signed division of 64-bit a by b, toward 0, and its remainder"""
    a, b = s(a), s(b)
    q = abs(a) // abs(b)
    if (a < 0) != (b < 0):
        q = -q
    return s(q), s(a - b * q)


def defined(a, b, signed):
    """False for a divisor of 0, and for INT64_MIN / -1 signed"""
    if u(b) == 0:
        return False
    return not (signed and s(a) == -M // 2 and s(b) == -1)


def muldiv(a, b):
    """a * b, a / b and a % b unsigned, and signed, as unsigned 64-bit values; 0 where undefined"""
    r = [u(a * b)]
    r += [u(a) // u(b), u(a) % u(b)] if defined(a, b, False) else [0, 0]
    r += [u(x) for x in sdiv(a, b)] if defined(a, b, True) else [0, 0]
    return r


def mixed():
    """(the C expression, its value as an unsigned 64-bit one) for each of R2-2's mixed-signedness folds"""
    r = []
    for ta in MIXEDTYPES:
        for tb in MIXEDTYPES:
            if ta[2] == tb[2]:
                continue
            bits = max(ta[1], tb[1])
            signed = ta[2] if ta[1] > tb[1] else tb[2] if tb[1] > ta[1] else False
            for a in ta[3]:
                for b in tb[3]:
                    ca, cb = sx(a, bits) if signed else a % (1 << bits), sx(b, bits) if signed else b % (1 << bits)
                    for op in MIXEDOPS:
                        if op == "/" or op == "%":
                            q = abs(ca) // abs(cb)
                            if (ca < 0) != (cb < 0):
                                q = -q
                            v = q if op == "/" else ca - cb * q
                            v = sx(v, bits) if signed else v % (1 << bits)
                        else:
                            v = int({"==": ca == cb, "!=": ca != cb, "<": ca < cb, "<=": ca <= cb, ">": ca > cb,
                                     ">=": ca >= cb}[op])
                        la = "((%s) %s%s)" % (ta[0], a if a >= 0 else "-%d" % -a, SUFFIX[ta[0]])
                        lb = "((%s) %s%s)" % (tb[0], b if b >= 0 else "-%d" % -b, SUFFIX[tb[0]])
                        if a > 0x7FFF and ta[1] == 16:
                            la = "((%s) 0x%XU)" % (ta[0], a)
                        if b > 0x7FFF and tb[1] == 16:
                            lb = "((%s) 0x%XU)" % (tb[0], b)
                        r.append(("(unsigned long long) (%s %s %s)" % (la, op, lb), u(v)))
    return r


def cmpmask(a, b):
    a, b = s(a), s(b)
    ua, ub = u(a), u(b)
    bits = [a < b, a <= b, a > b, a >= b, a == b, a != b, ua < ub, ua <= ub, ua > ub, ua >= ub]
    return sum(1 << i for i, x in enumerate(bits) if x)


def main():
    n = len(VALUES)
    out = []
    w = out.append
    w("/* GENERATED by test/oocc/gen/llong_table.py: don't edit; rerun it. */")
    w("/* oocc#123: the native back end's 64-bit operations against values Python computed. A failure returns")
    w("** the check's number (1-39), and leaves the operands' indexes in fail_i and fail_j. expect: 42 */")
    w("")
    w("#define N %d" % n)
    w("struct pair { unsigned long long add, sub, and_, or_, xor_; unsigned cmp; };")
    w("struct one { unsigned long long neg, com, shl[%d], sar[%d], shr[%d];" % (len(COUNTS), len(COUNTS), len(COUNTS)))
    w("             unsigned long long fromlong, fromulong, fromint, fromuint, fromshort, fromschar, fromuchar;")
    w("             long tolong; int not_, toint, tochar; };")
    w("static const long long v[N] = {")
    for x in VALUES:
        w("    %s," % lit(x))
    w("};")
    w("static const struct pair t[N * N] = {")
    for a in VALUES:
        for b in VALUES:
            f = [u(a + b), u(a - b), u(a & b), u(a | b), u(a ^ b)]
            w("    { " + ", ".join(ull(x) for x in f) + ", 0x%03X }," % cmpmask(a, b))
    w("};")
    w("static const struct one o[N] = {")
    for a in VALUES:
        shl = ", ".join(ull(a << c) for c in COUNTS)
        sar = ", ".join(ull(s(a) >> c) for c in COUNTS)
        shr = ", ".join(ull(u(a) >> c) for c in COUNTS)
        w("    { %s, %s," % (ull(-a), ull(~a)))
        w("      { %s }," % shl)
        w("      { %s }," % sar)
        w("      { %s }," % shr)
        w("      %s, %s, %s, %s, %s, %s, %s," % (ull(sx(a, 32)), ull(a & 0xFFFFFFFF), ull(sx(a, 16)), ull(a & 0xFFFF),
                                             ull(sx(a, 16)), ull(sx(a, 8)), ull(a & 0xFF)))
        w("      (long) 0x%08XUL, %d, (int) 0x%04XU, %d }," % (a & 0xFFFFFFFF, 1 if u(a) == 0 else 0, a & 0xFFFF,
                                                           sx(a, 8)))
    w("};")
    w("static const unsigned char counts[%d] = { %s };" % (len(COUNTS), ", ".join(str(c) for c in COUNTS)))
    w("int fail_i, fail_j;")
    w("")
    w("static int fail (int i, int j, int n)")
    w("{")
    w("    fail_i = i;")
    w("    fail_j = j;")
    w("    return n;")
    w("}")
    w("")
    for k, c in enumerate(CONSTS):
        w("static int const%d (int i)" % k)
        w("{")
        w("    long long a = v[i];")
        w("    unsigned long long ua = a;")
        w("    {")
        w("        static const unsigned long long e[N][5] = {")
        for a in VALUES:
            row = [u(a + c), u(a - c), u(a & c), u(a | c), u(a ^ c)]
            w("            { " + ", ".join(ull(x) for x in row) + " },")
        w("        };")
        w("        static const unsigned cm[N] = { %s };" % ", ".join("0x%03X" % cmpmask(a, c) for a in VALUES))
        w("        unsigned m;")
        L = lit(c)
        UL = ull(c)
        w("        if (ua + %s != e[i][0]) return 21;" % UL)
        w("        if (ua - %s != e[i][1]) return 22;" % UL)
        w("        if ((ua & %s) != e[i][2]) return 23;" % UL)
        w("        if ((ua | %s) != e[i][3]) return 24;" % UL)
        w("        if ((ua ^ %s) != e[i][4]) return 25;" % UL)
        w("        m = (a < %s) | (a <= %s) << 1 | (a > %s) << 2 | (a >= %s) << 3 | (a == %s) << 4 | (a != %s) << 5;"
          % ((L,) * 6))
        w("        m |= (ua < %s) << 6 | (ua <= %s) << 7 | (ua > %s) << 8 | (ua >= %s) << 9;" % ((UL,) * 4))
        w("        if (m != cm[i]) return 27;")
        w("        ua += %s;" % UL)
        w("        if (ua != e[i][0]) return 28;")
        w("        ua -= %s;" % UL)
        w("        ua ^= %s;" % UL)
        w("        if (ua != e[i][4]) return 29;")
        w("        ua = a;")
        w("        ua &= %s;" % UL)
        w("        if (ua != e[i][2]) return 26;")
        w("    }")
        w("    return 0;")
        w("}")
        w("")
    w("int main(void)")
    w("{")
    w("    int i, j, r;")
    w("    unsigned c, m;")
    w("    long long a, b;")
    w("    unsigned long long ua, ub;")
    w("    long l;")
    w("    unsigned long ul;")
    w("    int n;")
    w("    unsigned un;")
    w("    short sh;")
    w("    signed char sc;")
    w("    unsigned char uc;")
    w("    const struct pair* e;")
    w("    const struct one* p;")
    w("    for (i = 0; i < N; ++i) {")
    w("        for (j = 0; j < N; ++j) {")
    w("            a = v[i];")
    w("            b = v[j];")
    w("            ua = a;")
    w("            ub = b;")
    w("            e = &t[i * N + j];")
    w("            if (ua + ub != e->add) return fail (i, j, 1);")
    w("            if (ua - ub != e->sub) return fail (i, j, 2);")
    w("            if ((ua & ub) != e->and_) return fail (i, j, 3);")
    w("            if ((ua | ub) != e->or_) return fail (i, j, 4);")
    w("            if ((ua ^ ub) != e->xor_) return fail (i, j, 5);")
    w("            m = (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 | (a == b) << 4 | (a != b) << 5;")
    w("            m |= (ua < ub) << 6 | (ua <= ub) << 7 | (ua > ub) << 8 | (ua >= ub) << 9;")
    w("            if (m != e->cmp) return fail (i, j, 7);")
    w("            ua += ub;")
    w("            if (ua != e->add) return fail (i, j, 8);")
    w("            ua = a;")
    w("            ua -= ub;")
    w("            if (ua != e->sub) return fail (i, j, 9);")
    w("            ua = a;")
    w("            ua |= ub;")
    w("            if (ua != e->or_) return fail (i, j, 10);")
    w("        }")
    w("        a = v[i];")
    w("        ua = a;")
    w("        p = &o[i];")
    w("        if ((unsigned long long) -a != p->neg) return fail (i, 0, 12);")
    w("        if (~ua != p->com) return fail (i, 0, 13);")
    w("        if (!a != p->not_) return fail (i, 0, 14);")
    w("        if ((a ? 0 : 1) != p->not_) return fail (i, 0, 14);")
    w("        if ((int) a != p->toint) return fail (i, 0, 15);")
    w("        if ((signed char) a != p->tochar) return fail (i, 0, 16);")
    w("        if ((long) a != p->tolong) return fail (i, 0, 30);")
    w("        l = (long) a;")
    w("        ul = (unsigned long) a;")
    w("        n = (int) a;")
    w("        un = (unsigned) a;")
    w("        b = l;")
    w("        if ((unsigned long long) b != p->fromlong) return fail (i, 0, 31);")
    w("        ub = ul;")
    w("        if (ub != p->fromulong) return fail (i, 0, 32);")
    w("        b = n;")
    w("        if ((unsigned long long) b != p->fromint) return fail (i, 0, 33);")
    w("        ub = un;")
    w("        if (ub != p->fromuint) return fail (i, 0, 34);")
    w("        sh = (short) a;")
    w("        sc = (signed char) a;")
    w("        uc = (unsigned char) a;")
    w("        b = sh;")
    w("        if ((unsigned long long) b != p->fromshort) return fail (i, 0, 36);")
    w("        b = sc;")
    w("        if ((unsigned long long) b != p->fromschar) return fail (i, 0, 37);")
    w("        ub = uc;")
    w("        if (ub != p->fromuchar) return fail (i, 0, 38);")
    w("        if ((unsigned long) a != (unsigned long) p->tolong || (unsigned) a != (unsigned) p->toint) return fail (i, 0, 39);")
    w("        for (j = 0; j < %d; ++j) {" % len(COUNTS))
    w("            c = counts[j];")
    w("            if (ua << c != p->shl[j]) return fail (i, j, 17);")
    w("            if ((unsigned long long) (a >> c) != p->sar[j]) return fail (i, j, 18);")
    w("            if (ua >> c != p->shr[j]) return fail (i, j, 19);")
    w("            ub = ua;")
    w("            ub <<= c;")
    w("            if (ub != p->shl[j]) return fail (i, j, 35);")
    w("        }")
    for j, c in enumerate(COUNTS):
        w("        if (ua << %d != p->shl[%d] || (unsigned long long) (a >> %d) != p->sar[%d] || ua >> %d != p->shr[%d])"
          " return fail (i, %d, 20);" % (c, j, c, j, c, j, j))
    for k in range(len(CONSTS)):
        w("        if ((r = const%d (i)) != 0) return fail (i, %d, r);" % (k, k))
    w("    }")
    w("    return 42;")
    w("}")
    print("\n".join(out))


def fold():
    """llongfold.c: the compiler's folding of FOLDED's pairs against the host's, and against the run time's"""
    out = []
    w = out.append
    w("/* GENERATED by test/oocc/gen/llong_table.py fold: don't edit; rerun it. */")
    w("/* oocc#123: the compiler's folding of 64-bit + - ^ * / % and the ten compares, as static initialisers,")
    w("** against values Python computed, and the same operations at run time. A failure returns the check's number,")
    w("** and leaves the pair's index in fail_i. expect: 42 */")
    w("")
    w("struct fold { unsigned long long add, sub, xor_; unsigned cmp; };")
    w("struct mfold { unsigned long long mul, udiv, umod, sdiv, smod; };")
    nf = len(FOLDED)
    w("#define NF %d" % nf)
    w("static const long long fv[NF] = {")
    for x in FOLDED:
        w("    %s," % lit(x))
    w("};")
    w("/* The compiler's folding: every expression is a constant one */")
    w("static const struct fold folded[NF * NF] = {")
    for a in FOLDED:
        for b in FOLDED:
            A, B = lit(a), lit(b)
            cm = ("(%s < %s) | (%s <= %s) << 1 | (%s > %s) << 2 | (%s >= %s) << 3 | (%s == %s) << 4 | (%s != %s) << 5"
                  % ((A, B) * 6))
            UA, UB = ull(a), ull(b)
            cm += (" | (%s < %s) << 6 | (%s <= %s) << 7 | (%s > %s) << 8 | (%s >= %s) << 9" % ((UA, UB) * 4))
            w("    { %s + %s, %s - %s, %s ^ %s, %s }," % (UA, UB, UA, UB, UA, UB, cm))
    w("};")
    w("/* * / %, folded; 0 where C leaves the result undefined */")
    w("static const struct mfold mfolded[NF * NF] = {")
    for a in FOLDED:
        for b in FOLDED:
            A, B, UA, UB = lit(a), lit(b), ull(a), ull(b)
            f = ["%s * %s" % (UA, UB)]
            f += ["%s / %s" % (UA, UB), "%s %% %s" % (UA, UB)] if defined(a, b, False) else ["0", "0"]
            f += ["(unsigned long long) (%s / %s)" % (A, B), "(unsigned long long) (%s %% %s)" % (A, B)] \
                if defined(a, b, True) else ["0", "0"]
            w("    { %s }," % ", ".join(f))
    w("};")
    w("static const struct mfold mhost[NF * NF] = {")
    for a in FOLDED:
        for b in FOLDED:
            w("    { %s }," % ", ".join(ull(x) for x in muldiv(a, b)))
    w("};")
    mx = mixed()
    w("/* R2-2: 16-, 32- and 64-bit operands of mixed signedness, folded in their common type */")
    w("#define NM %d" % len(mx))
    w("static const unsigned long long mixed[NM] = {")
    for e, v in mx:
        w("    %s," % e)
    w("};")
    w("static const unsigned long long mixedhost[NM] = {")
    for e, v in mx:
        w("    %s," % ull(v))
    w("};")
    w("static const struct fold host[NF * NF] = {")
    for a in FOLDED:
        for b in FOLDED:
            w("    { %s, %s, %s, 0x%03X }," % (ull(a + b), ull(a - b), ull(a ^ b), cmpmask(a, b)))
    w("};")
    w("int fail_i;")
    w("")
    w("int main(void)")
    w("{")
    w("    int i;")
    w("    unsigned m;")
    w("    long long a, b;")
    w("    unsigned long long ua, ub;")
    w("    for (i = 0; i < NF * NF; ++i) {")
    w("        if (folded[i].add != host[i].add || folded[i].sub != host[i].sub || folded[i].xor_ != host[i].xor_ ||")
    w("            folded[i].cmp != host[i].cmp) { fail_i = i; return 1; }")
    w("        a = fv[i / NF];")
    w("        b = fv[i % NF];")
    w("        m = (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 | (a == b) << 4 | (a != b) << 5;")
    w("        ua = a;")
    w("        ub = b;")
    w("        m |= (ua < ub) << 6 | (ua <= ub) << 7 | (ua > ub) << 8 | (ua >= ub) << 9;")
    w("        if (ua + ub != host[i].add || ua - ub != host[i].sub || (ua ^ ub) != host[i].xor_ || m != host[i].cmp)")
    w("            { fail_i = i; return 2; }")
    w("        if (mfolded[i].mul != mhost[i].mul || mfolded[i].udiv != mhost[i].udiv ||")
    w("            mfolded[i].umod != mhost[i].umod || mfolded[i].sdiv != mhost[i].sdiv ||")
    w("            mfolded[i].smod != mhost[i].smod) { fail_i = i; return 3; }")
    w("    }")
    w("    for (i = 0; i < NM; ++i) {")
    w("        if (mixed[i] != mixedhost[i]) { fail_i = i; return 4; }")
    w("    }")
    w("    return 42;")
    w("}")
    print("\n".join(out))


def mul():
    """llongmul.c: * / % at run time, over VALUES' pairs and against MULCONSTS"""
    n = len(VALUES)
    assert s(VALUES[6]) == -M // 2       # INT64_MIN, whose / -1 is left out
    out = []
    w = out.append
    w("/* GENERATED by test/oocc/gen/llong_table.py mul: don't edit; rerun it. */")
    w("/* oocc#123, stage 2: the native back end's 64-bit * / % (n816_mul64 and the divide helpers, and the shifts")
    w("** and masks of a constant power of two) against values Python computed. A failure returns the check's number")
    w("** (1-29), and leaves the operands' indexes in fail_i and fail_j.")
    w("** cycles: 100000000 expect: 42 */")
    w("")
    w("#define N %d" % n)
    w("/* d: bit 0 the unsigned / and % defined, bit 1 the signed */")
    w("struct md { unsigned long long mul, udiv, umod, sdiv, smod; unsigned char d; };")
    w("static const long long v[N] = {")
    for x in VALUES:
        w("    %s," % lit(x))
    w("};")
    w("static const struct md t[N * N] = {")
    for a in VALUES:
        for b in VALUES:
            d = (1 if defined(a, b, False) else 0) | (2 if defined(a, b, True) else 0)
            w("    { %s, %d }," % (", ".join(ull(x) for x in muldiv(a, b)), d))
    w("};")
    w("int fail_i, fail_j;")
    w("")
    w("static int fail (int i, int j, int n)")
    w("{")
    w("    fail_i = i;")
    w("    fail_j = j;")
    w("    return n;")
    w("}")
    w("")
    for k, c in enumerate(MULCONSTS):
        L, UL = lit(c), ull(c)
        w("static int const%d (int i)" % k)
        w("{")
        w("    static const unsigned long long e[N][5] = {")
        for a in VALUES:
            w("        { %s }," % ", ".join(ull(x) for x in muldiv(a, c)))
        w("    };")
        w("    long long a = v[i], b;")
        w("    unsigned long long ua = a, ub;")
        w("    if (ua * %s != e[i][0]) return 21;" % UL)
        w("    if (ua / %s != e[i][1]) return 22;" % UL)
        w("    if (ua %% %s != e[i][2]) return 23;" % UL)
        w("    ub = ua;")
        w("    ub *= %s;" % UL)
        w("    if (ub != e[i][0]) return 24;")
        w("    ub = ua;")
        w("    ub /= %s;" % UL)
        w("    if (ub != e[i][1]) return 25;")
        w("    ub = ua;")
        w("    ub %%= %s;" % UL)
        w("    if (ub != e[i][2]) return 26;")
        g = "    " if c != -1 else "        "
        if c == -1:
            w("    if (i != 6) {")
        w(g + "if ((unsigned long long) (a / %s) != e[i][3]) return 27;" % L)
        w(g + "if ((unsigned long long) (a %% %s) != e[i][4]) return 28;" % L)
        w(g + "b = a;")
        w(g + "b /= %s;" % L)
        w(g + "if ((unsigned long long) b != e[i][3]) return 29;")
        if c == -1:
            w("    }")
        w("    return 0;")
        w("}")
        w("")
    w("int main(void)")
    w("{")
    w("    int i, j, r;")
    w("    long long a, b, x;")
    w("    unsigned long long ua, ub, ux;")
    w("    const struct md* e;")
    w("    for (i = 0; i < N; ++i) {")
    w("        for (j = 0; j < N; ++j) {")
    w("            a = v[i];")
    w("            b = v[j];")
    w("            ua = a;")
    w("            ub = b;")
    w("            e = &t[i * N + j];")
    w("            if (ua * ub != e->mul) return fail (i, j, 1);")
    w("            if ((unsigned long long) (a * b) != e->mul) return fail (i, j, 2);")
    w("            ux = ua;")
    w("            ux *= ub;")
    w("            if (ux != e->mul) return fail (i, j, 3);")
    w("            if (e->d & 1) {")
    w("                if (ua / ub != e->udiv) return fail (i, j, 4);")
    w("                if (ua % ub != e->umod) return fail (i, j, 5);")
    w("                ux = ua;")
    w("                ux /= ub;")
    w("                if (ux != e->udiv) return fail (i, j, 6);")
    w("                ux = ua;")
    w("                ux %= ub;")
    w("                if (ux != e->umod) return fail (i, j, 7);")
    w("            }")
    w("            if (e->d & 2) {")
    w("                if ((unsigned long long) (a / b) != e->sdiv) return fail (i, j, 8);")
    w("                if ((unsigned long long) (a % b) != e->smod) return fail (i, j, 9);")
    w("                x = a;")
    w("                x /= b;")
    w("                if ((unsigned long long) x != e->sdiv) return fail (i, j, 10);")
    w("                x = a;")
    w("                x %= b;")
    w("                if ((unsigned long long) x != e->smod) return fail (i, j, 11);")
    w("            }")
    w("        }")
    for k in range(len(MULCONSTS)):
        w("        if ((r = const%d (i)) != 0) return fail (i, %d, r);" % (k, k))
    w("    }")
    w("    return 42;")
    w("}")
    print("\n".join(out))


if __name__ == "__main__":
    if sys.argv[1:] == ["fold"]:
        fold()
    elif sys.argv[1:] == ["mul"]:
        mul()
    else:
        main()
