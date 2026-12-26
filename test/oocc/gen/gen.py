#!/usr/bin/env python3
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the random-program generator of the differential suite, test/oocc/diff.sh (handoff brief:
# plans/handoff/differential-test.md).
# Written by a C3 reviewer (C3(c)'s review, plans/c3-optimiser.md) and kept here as it was; only these lines are new.
#
#   python3 -I test/oocc/gen/gen.py SEED [promote] > t.c
#
# prints a C program; the same seed gives the same program on any host (random.Random(SEED), the standard library
# only). It covers ints, longs, unsigned and the three chars; global, static and const arrays; indexing from a
# symbol plus a constant and through pointers; a struct, a struct pointer and struct copies; for loops with break,
# if/else, switch with fall-through, && || ?: !, shifts, * / %, casts, ++ --, and calls with 1-4 arguments. Each
# program folds its values into a checksum with mix(), prints it (printf("%lx\n", ck)) and returns its low 7 bits.
# Not covered: floating point, pointers other than into these arrays and the struct, recursion, the stack beyond
# small frames, varargs other than printf, strings.
#
# "promote" (plans/r0-loop.md, review F1): a program -O's PromoteSlots can act on, which the default's mostly isn't
# (a local array's address is made by TSC, and the char types' 8-bit A refuses RegTrack's model): each function's
# array is static, and there are no char types (the struct's char members are ints); and some loops count a long
# down, "while (c0--)", from a few past 65536 (the low word's borrow inside the loop) or from 0-3 (the way out with
# 0), as DecLong rewrites. Otherwise the same. The default's programs are as they were for every seed.
#
# "llong" (oocc#216, design section 5): the default's programs with long long and unsigned long long among the
# types, their constants beyond 32 bits, and the checksum in 64 bits, printed with printf("%llx\n", ck), which links
# printf's 64-bit conversions (the compiler's import, D5). Otherwise the same.
"""Random small C programs for -O vs no -O differential testing on the native 65816 back end."""
import random, sys

seed = int(sys.argv[1])
PROMOTE = len(sys.argv) > 2 and sys.argv[2] == "promote"
LLONG = len(sys.argv) > 2 and sys.argv[2] == "llong"
R = random.Random(seed)

TYPES = ["int", "unsigned", "long", "unsigned long", "char", "unsigned char", "signed char"]
if PROMOTE:
    TYPES = TYPES[:4]
if LLONG:
    TYPES = TYPES + ["long long", "unsigned long long"]
CK = "unsigned long long" if LLONG else "unsigned long"
MIX = "long long" if LLONG else "long"

out = []
def emit(s): out.append(s)

emit("#include <stdio.h>")
emit(f"static {CK} ck;")
emit(f"static void mix({MIX} v) {{ ck = ck * 31 + ({CK}) v; }}")
if PROMOTE:
    emit("struct S { int a; long b; int c; unsigned d[3]; } gs = { 7, 70000L, 113, {1,2,3} }, gs2;")
else:
    emit("struct S { int a; long b; char c; unsigned char d[3]; } gs = { 7, 70000L, 'q', {1,2,3} }, gs2;")
emit("struct S *gp = &gs;")
NG = 4
gvars = []
for i in range(NG):
    t = R.choice(TYPES)
    gvars.append((f"g{i}", t))
    emit(f"{t} g{i} = {R.randint(-300, 300)};")
arrs = []
for i in range(3):
    t = R.choice(TYPES)
    st = R.choice(["", "static ", "static const "])
    vals = ", ".join(str(R.randint(-200, 200)) for _ in range(8))
    arrs.append((f"a{i}", t, st))
    emit(f"{st}{t} a{i}[8] = {{ {vals} }};")

def lit(t):
    if "long long" in t:
        return str(R.choice([R.randint(-2**40, 2**40), R.randint(-5, 5), 4294967295, 4294967296, -1,
                             2**63 - 1])) + "LL"
    if "char" in t:
        return str(R.randint(-5, 100))
    if "long" in t:
        return str(R.choice([R.randint(-70000, 70000), R.randint(-5, 5), 65535, 65536, -1])) + "L"
    return str(R.choice([R.randint(-300, 300), R.randint(-3, 3), 255, 256, -1, 32767]))

def expr(vars_, d=0):
    """an int/long-ish expression"""
    if d > 3 or R.random() < 0.3:
        c = R.random()
        if c < 0.5 and vars_:
            return R.choice(vars_)[0]
        if c < 0.7:
            a = R.choice([a for a in arrs])
            return f"{a[0]}[({expr(vars_, d+2)}) & 7]"
        if c < 0.75:
            a = R.choice([a for a in arrs])
            k2 = R.random()
            if k2 < 0.4:
                return f"({a[0]} + 4)[(({expr(vars_, d+2)}) % 4) & ~1]"
            if k2 < 0.7:
                return f"({a[0]} + 4)[(({expr(vars_, d+2)}) & 3) - 2]"
            return f"*(&{a[0]}[4] - (({expr(vars_, d+2)}) & 3))"
        if c < 0.8:
            return R.choice(gvars + [("gs.a", "int"), ("gs.b", "long"), ("gs.c", "char"), ("gp->a", "int"), ("gp->c", "char")])[0]
        return lit(R.choice(TYPES))
    k = R.random()
    a = expr(vars_, d+1); b = expr(vars_, d+1)
    if k < 0.35:
        op = R.choice(["+", "-", "&", "|", "^", "*"])
        return f"({a} {op} {b})"
    if k < 0.45:
        op = R.choice(["/", "%"])
        return f"({a} {op} (({b}) | 1))"
    if k < 0.55:
        op = R.choice(["<<", ">>"])
        return f"({a} {op} (({b}) & 15))"
    if k < 0.75:
        op = R.choice(["<", "<=", ">", ">=", "==", "!="])
        return f"({a} {op} {b})"
    if k < 0.82:
        op = R.choice(["&&", "||"])
        return f"({a} {op} {b})"
    if k < 0.87:
        return f"(!{a})"
    if k < 0.92:
        return f"({cond(vars_, d+1)} ? {a} : {b})"
    if k < 0.96:
        return f"(({R.choice(TYPES)}) {a})"
    return f"(-({a}))"

def cond(vars_, d=0):
    a = expr(vars_, d+1); b = expr(vars_, d+1)
    k = R.random()
    if k < 0.6:
        op = R.choice(["<", "<=", ">", ">=", "==", "!="])
        return f"({a} {op} {b})"
    if k < 0.8:
        return f"({a})"
    if k < 0.9:
        return f"(!({a}))"
    return f"({cond(vars_, d+2)} {R.choice(['&&','||'])} {cond(vars_, d+2)})"

funcs = []
def gen_func(idx):
    nparams = R.randint(1, 4)
    params = [(f"p{i}", R.choice(TYPES)) for i in range(nparams)]
    rt = R.choice(TYPES)
    name = f"f{idx}"
    lines = []
    locs = [(f"l{i}", R.choice(TYPES)) for i in range(R.randint(1, 4))]
    vars_ = params + locs
    for (n, t) in locs:
        lines.append(f"    {t} {n} = {lit(t)};")
    lines.append("    int i, j0, j1, j2;")
    if PROMOTE:
        lines.append("    unsigned long c0 = 0;")
        lines.append("    long c1 = 0;")
    lines.append("    static int arr[6];" if PROMOTE else "    int arr[6];")
    lines.append("    for (i = 0; i < 6; ++i) arr[i] = i * 3 - 7;")
    lines.append("    j0 = j1 = j2 = 0;")
    vars2 = vars_ + [("arr[(i) & 3]", "int"), ("i", "int"), ("j0", "int")]
    def stmts(depth, n):
        res = []
        for _ in range(n):
            k = R.random()
            ind = "    " * (depth + 1)
            tgt = R.choice(vars_ + [(g, t) for g, t in gvars])[0]
            if PROMOTE and depth < 2 and R.random() < 0.15:
                # a long counted down: across the low word's borrow, then out at 0
                c = f"c{depth}"                        # c1 inside c0's loop, never c0 again
                if R.random() < 0.5:
                    res.append(f"{ind}{c} = 65536L + (({expr(vars2, 2)}) & 3);")
                    res.append(f"{ind}while ({c}--) {{")
                    res += stmts(depth + 1, R.randint(1, 2))
                    res.append(f"{ind}    if ({c} < 65534L) break;")
                else:
                    res.append(f"{ind}{c} = ({expr(vars2, 2)}) & 3;")
                    res.append(f"{ind}while ({c}--) {{")
                    res += stmts(depth + 1, R.randint(1, 2))
                res.append(f"{ind}}}")
                res.append(f"{ind}mix({c});")
                continue
            if k < 0.35:
                op = R.choice(["=", "+=", "-=", "^=", "|=", "&="])
                res.append(f"{ind}{tgt} {op} {expr(vars2)};")
            elif k < 0.45:
                res.append(f"{ind}arr[({expr(vars2)}) & 3] = {expr(vars2)};")
            elif k < 0.6 and depth < 3:
                res.append(f"{ind}if {cond(vars2)} {{")
                res += stmts(depth + 1, R.randint(1, 3))
                if R.random() < 0.5:
                    res.append(f"{ind}}} else {{")
                    res += stmts(depth + 1, R.randint(1, 3))
                res.append(f"{ind}}}")
            elif k < 0.68 and depth < 2:
                res.append(f"{ind}for (j{depth} = 0; j{depth} < {R.randint(1,5)}; ++j{depth}) {{")
                res += stmts(depth + 1, R.randint(1, 3))
                if R.random() < 0.3:
                    res.append(f"{ind}    if {cond(vars2)} break;")
                res.append(f"{ind}}}")
            elif k < 0.78 and funcs:
                fn, fps, frt = R.choice(funcs)
                args = ", ".join(expr(vars2, 2) for _ in fps)
                res.append(f"{ind}{tgt} = {fn}({args});")
            elif k < 0.84 and depth < 3:
                res.append(f"{ind}switch (({expr(vars2)}) & 3) {{")
                for c in range(3):
                    res.append(f"{ind}case {c}: {tgt} += {expr(vars2, 2)}; {'break;' if R.random()<0.7 else ''}")
                res.append(f"{ind}default: {tgt} ^= 5;")
                res.append(f"{ind}}}")
            elif k < 0.87:
                res.append(f"{ind}{tgt}{R.choice(['++','--'])};")
            elif k < 0.9:
                res.append(f"{ind}{R.choice(['gs.a','gs.b','gs.c','gp->d[(i)&1]','gs.d[2]'])} {R.choice(['=','+=','^='])} {expr(vars2)};")
                if R.random() < 0.3:
                    res.append(f"{ind}gs2 = gs; mix(gs2.b + gs2.d[1]);")
            else:
                res.append(f"{ind}mix({expr(vars2)});")
        return res
    lines += stmts(0, R.randint(3, 8))
    for (n, t) in vars_:
        lines.append(f"    mix({n});")
    lines.append(f"    return {expr(vars_)};")
    ps = ", ".join(f"{t} {n}" for n, t in params)
    emit(f"static {rt} {name}({ps}) {{")
    out.extend(lines)
    emit("}")
    funcs.append((name, params, rt))

for i in range(R.randint(2, 4)):
    gen_func(i)

emit("int main(void) {")
emit(f"    {MIX} r;")
for _ in range(R.randint(2, 5)):
    fn, fps, frt = R.choice(funcs)
    args = ", ".join(lit(t) for _, t in fps)
    emit(f"    r = {fn}({args}); mix(r);")
for g, t in gvars:
    emit(f"    mix({g});")
emit('    printf("%llx\\n", ck);' if LLONG else '    printf("%lx\\n", ck);')
emit("    return (int) (ck & 0x7F);")
emit("}")
print("\n".join(out))
