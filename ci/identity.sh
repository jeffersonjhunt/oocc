#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ci/identity.sh: does this tree produce the same output as a base commit? A developer tool for a unit whose claim is
# "no output change" (plans/testing-after-1.0.md, answer 2), not a step of ci/check.sh.
#
# Usage: ci/identity.sh BASE [--head] [--map OLD=NEW]... [--oodos PATH [--oodos-ref REF]] [--oofs PATH]
#                       [--cache DIR] [-j N] [--keep]
#   BASE         the commit to compare with (main, a sha, ...)
#   --head       compare the committed HEAD (default: the working tree, tracked and untracked files, not ignored)
#   --map O=N    read the identifier O (or _O, __O ...) as N in the base's text, strings and file names, for a
#                rename; O*=N* maps every identifier starting O (repeatable, applied in order; each prints the
#                replacements and the names it touched)
#   --oodos PATH also oodos's OOFS.BIN, ECHO.816 and CTEST.816, built by its tools/toolchain/oocc.sh with each
#                build: XDG_CACHE_HOME in the work folder, where OOCC_PIN=identity is a link to the base's build,
#                then to this tree's. PATH is copied first (`git archive` of REF, default origin/main, if it is a git
#                checkout) and never written; oofs comes from --oofs (default ~/workspace/oofs) at the copy's OOFS_PIN.
#                For example: --oodos ~/workspace/oodos
#   --cache DIR  where the base is built, in DIR/<full sha>-<this script's hash>, and kept for later runs (default:
#                ${TMPDIR:-/tmp}/oocc-identity; or OOCC_IDENTITY_CACHE)
#   -j N         parallel jobs (default: the CPU count)
#   --keep       keep the work folder (the current tree's build and the oodos copies) afterwards
#
# Both trees are built (make bin, make lib) outside this checkout, which it never writes. Compared: the libraries
# (libwrk's .s and .o, lib/'s .cfg, each .lib's members and their objects, the library build's warnings); test/corpus
# val, ref and misc and test/oocc's C sources, each tree's own, by `cc65 [--data-model large] [-O] -I include` in four
# modes (small, small -O, large, large -O): assembly, messages and exit codes; each then assembled by ca65 and linked
# by ld65 with run816's config and library for its model, and in the large model by `cl65 -t oodos` (-O: plain;
# otherwise --bank-align): the images, messages and exit codes; with --oodos, the three programs and OOFS's
# warnings.txt. An object's build metadata is not compared: its assembly time, its files' times and sizes, and the
# tree's path in its strings (two builds of one tree differ in these alone). Its line numbers (line infos, spans and
# the references to them) are compared apart: an object differing in them alone is a note, not a difference.
#
# What a SAME covers: each path that differs between BASE and the tree compared is
#   - read as input: a C or assembly source or header compiled or assembled here (the dependencies cc65 and ca65
#     report), or a cfg/ file copied into lib/;
#   - ran: a .c or .h under src/ each of whose changed hunks ran. The current tree's tools are built with gcc
#     --coverage -O0 (their outputs are compared with the base's, built as usual, so any effect of that is a
#     difference) and gcov says which lines ran; the base's are compiled so too, for which of its lines hold code.
#     A hunk is covered if one of its new lines ran; if no line of it holds code on either side (a declaration, a
#     brace), if it is inside a function that ran; or if it differs from the base only in comments and white
#     space. Anything else is not covered: lines that held code and now hold none (a deletion, `if (x && 0)`), code
#     that didn't run, and a table, macro or type at file scope;
#   - ran, for src/Makefile and libsrc/Makefile (built as `make -C src bin`, `make -C libsrc all`): each hunk in a
#     rule make ran (make --trace; a define's body, if an $(eval $(call ...)) of it ran), or comments only;
#   - content (*.md, licenses/, LICENSE: listed, not blocking);
#   - or not covered: anything else (the top Makefile, od65, asminc/ files nothing assembled, test scripts, ci/ ...).
#
# It prints the changed paths' count, one line per class of difference (a count and an example), each map's
# replacements, then the verdict: `identity: SAME` (exit 0), `identity: DIFFERENT (<n> classes)` (exit 1),
# `identity: NOT COVERED (<n> paths)`, no difference but a changed path not covered, never SAME (exit 3), or
# `identity: nothing changed` (exit 2). A usage or build error, or nothing compared, exits 2.

set -e
# (an installed oocc's or another tree's: each tree's tools must find their own)
unset OOCC_HOME OOCC_LIB OOCC_OBJ OOCC_CFG OOCC_INC OOCC_ASMINC PREFIX DESTDIR
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
MODES="small small-O large large-O"

# Internal: --compile TREE OUT FILE...: each FILE (relative to TREE) in each mode, into OUT/MODE/FILE: .s, .msg
# (stdout and stderr), .rc (exit code) and .d (its dependencies) by cc65; then .amsg, .arc and .ad by ca65; .lmsg,
# .lrc and .bin (the image's sha256) by ld65; in the large model .cmsg, .crc and .816 (sha256) by cl65 -t oodos
if [ "${1:-}" = --compile ]; then
    tree=$2 out=$3
    shift 3
    cd "$tree"
    # run NAME COMMAND...: its output to $o.NAMEmsg, its exit code to $o.NAMErc; 0 if it passed
    run() {
        n=$1
        shift
        set +e
        "$@" >"$o.${n}msg" 2>&1
        r=$?
        set -e
        echo $r >"$o.${n}rc"
        return $r
    }
    sum() { if [ -f "$1" ]; then sha256sum <"$1" | cut -c1-64 >"$2"; rm -f "$1"; fi; }
    for f in "$@"; do
        for m in $MODES; do
            case $m in
                small) a= cfg=run816 lib=oocc ;;
                small-O) a=-O cfg=run816 lib=oocc ;;
                large) a="--data-model large" cfg=run816-large lib=oocc-large ;;
                large-O) a="--data-model large -O" cfg=run816-large lib=oocc-large ;;
            esac
            o=$out/$m/$f
            mkdir -p "${o%/*}"
            # shellcheck disable=SC2086 # a is words
            run "" bin/cc65 $a -I include --create-dep "$o.d" -o "$o.s" "$f" || continue
            run a bin/ca65 --create-dep "$o.ad" -o "$o.o" "$o.s" || continue
            run l bin/ld65 -C "lib/$cfg.cfg" -o "$o.image" "$o.o" "lib/$lib.lib" || true
            sum "$o.image" "$o.bin"
            case $m in
                large) run c bin/cl65 -t oodos --bank-align -o "$o.image" "$o.o" || true ;;
                large-O) run c bin/cl65 -t oodos -o "$o.image" "$o.o" || true ;;
            esac
            sum "$o.image" "$o.816"
            rm -f "$o.o"
        done
    done
    exit 0
fi

usage() {
    echo "usage: $0 BASE [--head] [--map OLD=NEW]... [--oodos PATH [--oodos-ref REF]] [--oofs PATH]" \
         "[--cache DIR] [-j N] [--keep]" >&2
    exit 2
}
die() { echo "ci/identity.sh: $*" >&2; exit 2; }

BASE=
HEAD=0
OODOS=
OODOS_REF=
OOFS_REPO=$HOME/workspace/oofs
CACHE=${OOCC_IDENTITY_CACHE:-${TMPDIR:-/tmp}/oocc-identity}
J=$(nproc 2>/dev/null || echo 4)
KEEP=0
MAPS=
nl='
'
while [ $# -gt 0 ]; do
    case $1 in
        --head) HEAD=1; shift ;;
        --map)
            [ $# -ge 2 ] || usage
            case $2 in ?*=*) ;; *) usage ;; esac
            MAPS=$MAPS$2$nl; shift 2 ;;
        --oodos) [ $# -ge 2 ] || usage; OODOS=$2; shift 2 ;;
        --oodos-ref) [ $# -ge 2 ] || usage; OODOS_REF=$2; shift 2 ;;
        --oofs) [ $# -ge 2 ] || usage; OOFS_REPO=$2; shift 2 ;;
        --cache) [ $# -ge 2 ] || usage; CACHE=$2; shift 2 ;;
        -j) [ $# -ge 2 ] || usage; J=$2; shift 2 ;;
        --keep) KEEP=1; shift ;;
        -*) usage ;;
        *) [ -z "$BASE" ] || usage; BASE=$1; shift ;;
    esac
done
[ -n "$BASE" ] || usage
[ -z "$OODOS_REF" ] || [ -n "$OODOS" ] || usage

ROOT=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
SHA=$(git -C "$ROOT" rev-parse --verify --quiet "$BASE^{commit}") || die "no commit '$BASE'"
T0=$(date +%s)

# The work folder: the current tree's build, the oodos copies
mkdir -p "$CACHE"
W=$(mktemp -d "$CACHE/current.XXXXXX")
cleanup() {
    [ -d "$W" ] || return 0
    if [ "$KEEP" = 1 ]; then echo "kept: $W"; else chmod -R u+w "$W" 2>/dev/null; rm -rf "$W"; fi
}
trap cleanup EXIT
trap 'exit 2' INT TERM

# The paths that differ between BASE and the tree compared (both sides of a rename)
if [ "$HEAD" = 1 ]; then
    WHAT="HEAD ($(git -C "$ROOT" rev-parse --short HEAD))"
    git -C "$ROOT" diff --name-only --no-renames "$SHA" HEAD >"$W/changed"
else
    WHAT="the working tree (HEAD $(git -C "$ROOT" rev-parse --short HEAD), its tracked and untracked files)"
    { git -C "$ROOT" diff --name-only --no-renames "$SHA" && git -C "$ROOT" ls-files -o --exclude-standard; } |
        LC_ALL=C sort -u >"$W/changed"
fi
# and their hunks (-U0), for what ran
if [ "$HEAD" = 1 ]; then
    git -C "$ROOT" diff -U0 --no-renames "$SHA" HEAD >"$W/hunks"
else
    git -C "$ROOT" diff -U0 --no-renames "$SHA" >"$W/hunks"
fi
echo "ci/identity.sh: $WHAT against $SHA: $(wc -l <"$W/changed" | tr -d ' ') paths changed"
if [ ! -s "$W/changed" ]; then
    echo "identity: nothing changed"
    exit 2
fi

# build SIDE [COVERAGE]: SIDE/tree's tools (make -C src bin, as make bin does), then its libraries (make -C libsrc,
# as make lib does) with cc65 and ca65 through wrappers that keep their dependencies in SIDE/deps; each log whole per
# command (its warnings are compared, so not interleaved with another's), and make's --trace. With COVERAGE, the
# tools by gcc --coverage -O0. A failed build is kept.
build() {
    t=$1/tree
    mkdir -p "$1/wrap" "$1/deps"
    for x in cc65 ca65; do
        printf '#!/bin/sh\nd=$(mktemp "%s/XXXXXXXX")\npwd >"$d.cwd"\nexec "%s" --create-dep "$d" "$@"\n' \
            "$1/deps" "$t/bin/$x" >"$1/wrap/$x"
        chmod +x "$1/wrap/$x"
    done
    if [ -n "${2:-}" ]; then
        set -- "$1" "USER_CFLAGS=--coverage -O0" LDFLAGS=--coverage
    else
        set -- "$1"
    fi
    make -j"$J" --output-sync=target --trace QUIET=1 "BUILD_ID=Git identity" -C "$t/src" bin "$@" \
        >"$1/bin.log" 2>&1 || failed "$1/bin.log"
    make -j"$J" --output-sync=target --trace QUIET=1 -C "$t/libsrc" all CC65="$1/wrap/cc65" CA65="$1/wrap/ca65" \
        >"$1/lib.log" 2>&1 || failed "$1/lib.log"
}
failed() {
    tail -20 "$1" >&2
    KEEP=1
    trap - EXIT
    die "the build failed (the log, kept: $1)"
}
# outputs SIDE: SIDE/tree built, into SIDE/out: the corpus's compiles, each library's member list and members
outputs() {
    t=$1/tree o=$1/out
    mkdir -p "$o/corpus" "$o/libx"
    dirs=
    for d in test/corpus/val test/corpus/ref test/corpus/misc test/oocc; do
        [ ! -d "$t/$d" ] || dirs="$dirs $d"
    done
    [ -n "$dirs" ] || die "$t: none of test/corpus/val, ref, misc or test/oocc"
    # shellcheck disable=SC2086 # dirs is words
    (cd "$t" && find $dirs -name '*.c' -type f | LC_ALL=C sort) >"$o/sources"
    [ -s "$o/sources" ] || die "$t: no C sources in$dirs"
    xargs -P "$J" -n 8 sh "$SELF" --compile "$t" "$o/corpus" <"$o/sources" || die "$t: the compiles didn't run"
    for l in "$t"/lib/*.lib; do
        [ -f "$l" ] || continue
        n=$(basename "$l" .lib)
        mkdir -p "$o/libx/$n"
        "$t/bin/ar65" t "$l" >"$o/libx/$n/members.txt"
        # shellcheck disable=SC2046 # the member names are words
        (cd "$o/libx/$n" && "$t/bin/ar65" x "$l" $(cat members.txt))
    done
}

# The base: built once per sha and form of this script, beside its final place, then moved there (two runs at once
# never share a half-built one)
B=$CACHE/$SHA-$(sha256sum <"$SELF" | cut -c1-12)
if [ -f "$B/.done" ]; then
    BASE_HOW=cached
else
    rm -rf "$B"
    nb=$(mktemp -d "$B.XXXXXX")
    trap 'rm -rf "$nb"; cleanup' EXIT
    mkdir "$nb/tree"
    # (built here, then moved: its objects' strings and its dependencies name this folder)
    echo "$nb" >"$nb/.builtat"
    git -C "$ROOT" archive "$SHA" | tar -x -C "$nb/tree"
    echo "ci/identity.sh: building the base in $B"
    build "$nb"
    # its tools compiled again by gcc --coverage, for their line tables alone (which lines hold code)
    mkdir "$nb/cov"
    cp -R "$nb/tree/src" "$nb/cov/src"
    make -j"$J" QUIET=1 "BUILD_ID=Git identity" -C "$nb/cov/src" bin "USER_CFLAGS=--coverage -O0" \
        LDFLAGS=--coverage >"$nb/cov.log" 2>&1 || failed "$nb/cov.log"
    outputs "$nb"
    : >"$nb/.done"
    if ! mv -T "$nb" "$B" 2>/dev/null; then
        [ -f "$B/.done" ] || die "can't put the base at $B"
        rm -rf "$nb"
    fi
    trap cleanup EXIT
    BASE_HOW=built
fi
T1=$(date +%s)

# The current tree
C=$W/current
mkdir -p "$C/tree"
if [ "$HEAD" = 1 ]; then
    git -C "$ROOT" archive HEAD | tar -x -C "$C/tree"
else
    # what git would see, but for tracked files deleted here
    git -C "$ROOT" ls-files -z -co --exclude-standard |
        python3 -I -c 'import os, sys
r = sys.argv[1]
for p in sys.stdin.buffer.read().split(b"\0"):
    if p and os.path.lexists(os.path.join(r.encode(), p)):
        sys.stdout.buffer.write(p + b"\0")' "$ROOT" |
        tar -C "$ROOT" --null -T - -cf - | tar -x -C "$C/tree"
fi
build "$C" coverage
outputs "$C"
T2=$(date +%s)

# oodos's three programs, by its oocc.sh, from a copy, with each build put where oocc.sh looks for OOCC_PIN's
OD=
if [ -n "$OODOS" ]; then
    OD=$W/oodos
    mkdir -p "$OD/src" "$OD/oofs" "$OD/xdg/oodos"
    if [ -n "$OODOS_REF" ] || [ -d "$OODOS/.git" ] || [ -f "$OODOS/.git" ]; then
        OODOS_REF=${OODOS_REF:-origin/main}
        git -c safe.directory='*' -C "$OODOS" archive "$OODOS_REF" | tar -x -C "$OD/src" ||
            die "no $OODOS_REF in $OODOS"
    else
        cp -R "$OODOS/." "$OD/src"
    fi
    [ -f "$OD/src/tools/toolchain/oocc.sh" ] || die "$OODOS${OODOS_REF:+ at $OODOS_REF}: no tools/toolchain/oocc.sh"
    pin=$(sed -n 's/^set(OOFS_PIN \([0-9a-f]*\))$/\1/p' "$OD/src/test/oo2/CMakeLists.txt")
    [ -n "$pin" ] || die "$OODOS: no OOFS_PIN in test/oo2/CMakeLists.txt"
    git -c safe.directory='*' -C "$OOFS_REPO" archive "$pin" | tar -x -C "$OD/oofs" || die "no oofs $pin in $OOFS_REPO"
    chmod -R a-w "$OD/src" "$OD/oofs"
    echo "ci/identity.sh: oodos ${OODOS_REF:-(a copy)} from $OODOS, oofs $pin"
    # OOCC_PIN=identity names the base's build, then the current tree's: one path, so that no path differs
    p=identity
    for s in base current; do
        if [ $s = base ]; then t=$B/tree; else t=$C/tree; fi
        [ -f "$t/.built" ] || echo "$p" >"$t/.built"
        rm -f "$OD/xdg/oodos/oocc-$p"
        ln -s "$t" "$OD/xdg/oodos/oocc-$p"
        o=$OD/$s
        mkdir -p "$o"
        oc() {
            env XDG_CACHE_HOME="$OD/xdg" OOCC_PIN="$p" OSLIB="$o/oslib/os.lib" \
                sh "$OD/src/tools/toolchain/oocc.sh" "$@" >>"$o/log" 2>&1
        }
        oc oofs "$OD/oofs" "$o/oofsbin" || { tail -20 "$o/log" >&2; die "oodos's OOFS.BIN by the $s didn't build"; }
        oc oslib "$o/oslib" || { tail -20 "$o/log" >&2; die "oodos's os.lib by the $s didn't build"; }
        for n in ECHO CTEST; do
            f=$OD/src/test/oo2/progs/$(echo $n | tr A-Z a-z).c
            oc prog816 "$o/$n" $n "$f" || { tail -20 "$o/log" >&2; die "oodos's $n.816 by the $s didn't build"; }
        done
    done
fi
T3=$(date +%s)

# The comparison
printf '%s' "$MAPS" >"$W/maps"
set +e
python3 -I - "$B" "$C" "$W/maps" "$W/changed" "$W/hunks" "$OD" <<'EOF'
import json, os, re, subprocess, sys

B, C, mapfile, changedfile, hunkfile, OD = sys.argv[1:7]
MODES = ["small", "small-O", "large", "large-O"]
ID = "A-Za-z0-9_"

# where the base was built (it was moved to B afterwards)
BUILT = open(B + "/.builtat").read().strip() if os.path.exists(B + "/.builtat") else B

# the maps: whole identifiers, but for leading underscores (the assembler's name for a C name has one more), and
# O*=N*: every identifier starting O; each counting its replacements and the names it touched
MAPS = []
for line in open(mapfile).read().splitlines():
    if not line:
        continue
    o, n = line.split("=", 1)
    pre = f"(?<![{ID}])(_*)" if re.match(f"[{ID}]", o) else "()"
    if o.endswith("*"):
        o, n = o[:-1], n[:-1] if n.endswith("*") else n
        rx = re.compile(pre + re.escape(o) + f"([{ID}]*)")
        sub = (lambda n: lambda m: m.group(1) + n + m.group(2))(n)
    else:
        post = f"(?![{ID}])" if re.search(f"[{ID}]$", o) else ""
        rx = re.compile(pre + re.escape(o) + post)
        sub = (lambda n: lambda m: m.group(1) + n)(n)
    MAPS.append({"text": line, "rx": rx, "sub": sub, "count": 0, "names": set()})

def mapped_text(s):
    for m in MAPS:
        def one(x, m=m):
            m["count"] += 1
            m["names"].add(x.group(0))
            return m["sub"](x)
        s = m["rx"].sub(one, s)
    return s

def norm(data, side, mapped):
    """text, with the side's folders as <tree> and <side>, and the maps applied to the base's"""
    s = data.decode("latin-1")
    for d in ([BUILT, B] if side == B else [side]):
        s = s.replace(d + "/tree", "<tree>").replace(d, "<side>")
    if mapped:
        s = mapped_text(s)
    return s

def var(b, i):
    v = sh = 0
    while True:
        c = b[i]
        i += 1
        v |= (c & 0x7F) << sh
        sh += 7
        if not c & 0x80:
            return v, i

# An object, as ca65 writes it (src/ca65/objfile.c and the writers it calls)
SECTIONS = ["options", "files", "segments", "imports", "exports", "debug symbols", "line infos", "strings",
            "assertions", "scopes", "spans"]
# what holds line numbers alone: an object differing only there is a note
LINES = {"line infos", "spans", "line references"}

def lis(b, i):
    """past a list of line info references, and the list"""
    n, j = var(b, i)
    for _ in range(n):
        _, j = var(b, j)
    return j, b[i:j]

def expr(b, i):
    op = b[i]
    i += 1
    if op == 0:                                         # EXPR_NULL
        return i
    if op == 0x81:                                      # EXPR_LITERAL
        return i + 4
    if op & 0x80:                                       # EXPR_SYMBOL, EXPR_SECTION
        return var(b, i)[1]
    return expr(b, expr(b, i))                          # an operator: its left, then its right

def strip(name, b):
    """a section with its line info references taken out: (the rest, the references)"""
    if name not in ("segments", "imports", "exports", "assertions") or not b:
        return b, b""
    out, refs = bytearray(), bytearray()
    cnt, i = var(b, 0)
    out += b[:i]
    for _ in range(cnt):
        s = i
        if name == "segments":
            i += 4                                      # its size, which counts the references
            for _ in range(4):                          # name, flags, size, alignment
                _, i = var(b, i)
            i += 1                                      # address size
            frags, i = var(b, i)
            out += b[s + 4:i]
            for _ in range(frags):
                f = i
                t = b[i] & 0x38
                i += 1
                if t == 0x00:                           # FRAG_LITERAL
                    ln, i = var(b, i)
                    i += ln
                elif t in (0x08, 0x10):                 # FRAG_EXPR, FRAG_SEXPR
                    i = expr(b, i)
                else:                                   # FRAG_FILL
                    _, i = var(b, i)
                out += b[f:i]
                i, r = lis(b, i)
                refs += r + b"|"
            continue
        if name == "imports":
            i += 1
            _, i = var(b, i)
        elif name == "exports":
            flags, i = var(b, i)
            i += 1 + (flags & 7)                        # its address size, its constructor/destructor bytes
            _, i = var(b, i)
            i = expr(b, i) if flags & 0x10 else i + 4
            if flags & 0x08:
                _, i = var(b, i)
        else:
            i = expr(b, i)
            _, i = var(b, i)
            _, i = var(b, i)
        out += b[s:i]
        for _ in range(1 if name == "assertions" else 2):
            i, r = lis(b, i)
            refs += r + b"|"
    if i != len(b):
        raise ValueError(f"{name}: {len(b) - i} bytes past its last entry")
    return bytes(out), bytes(refs)

def obj(data, side, mapped):
    """an object, its build metadata set aside: each section, by name. None if it isn't one"""
    if len(data) < 96 or data[:4] != b"\x55\x7a\x6e\x61":
        return None
    w = [int.from_bytes(data[8 + 4 * k:12 + 4 * k], "little") for k in range(22)]
    sec = {n: data[w[2 * k]:w[2 * k] + w[2 * k + 1]] for k, n in enumerate(SECTIONS)}
    out = {"header": data[4:8], "line references": b""}
    for n, b in sec.items():
        try:
            out[n], r = strip(n, b)
        except (ValueError, IndexError):
            # not read as expected (a new field?): the whole section compared, its line numbers too
            out[n], r = b, b""
        out["line references"] += r
    o = sec["options"]
    cnt, i = var(o, 0)
    opts = []
    for _ in range(cnt):
        t = o[i]
        v, i = var(o, i + 1)
        opts.append((t, 0 if t == 0x40 else v))        # OPT_DATETIME: when it was assembled
    out["options"] = opts
    f = sec["files"]
    cnt, i = var(f, 0)
    names = []
    for _ in range(cnt):
        nm, i = var(f, i)
        _, i = var(f, i + 4)                            # its time (32 bits) and its size
        names.append(nm)
    out["files"] = names
    p = sec["strings"]
    cnt, i = var(p, 0)
    strs = []
    for _ in range(cnt):
        ln, i = var(p, i)
        strs.append(norm(p[i:i + ln], side, mapped))
        i += ln
    out["strings"] = strs
    return out

classes = {}
notes = {}
compared = {"library": 0, "corpus": 0, "oodos": 0}

def differ(cls, example, into=classes):
    into.setdefault(cls, [0, example])[0] += 1

def walk(top, exts):
    got = {}
    if os.path.isdir(top):
        for d, _, fs in os.walk(top):
            for f in fs:
                if f.endswith(exts):
                    p = os.path.relpath(os.path.join(d, f), top)
                    got[p] = os.path.join(d, f)
    return got

def compare(area, label, btop, ctop, exts, kind):
    """every file under btop (its names mapped) against ctop's"""
    bs = {mapped_text(p): f for p, f in walk(btop, exts).items()}
    cs = walk(ctop, exts)
    for p in sorted(set(bs) | set(cs)):
        if p not in cs:
            differ(f"{label}: only in the base", p)
            continue
        if p not in bs:
            differ(f"{label}: only in the current tree", p)
            continue
        compared[area] += 1
        kind(label, p, open(bs[p], "rb").read(), open(cs[p], "rb").read())

WHAT = {".s": "assembly", ".msg": "messages", ".rc": "exit codes", ".cfg": "configurations", ".txt": "member lists",
        ".amsg": "ca65 messages", ".arc": "ca65 exit codes", ".lmsg": "ld65 messages", ".lrc": "ld65 exit codes",
        ".bin": "ld65 images (run816)", ".cmsg": "cl65 -t oodos messages", ".crc": "cl65 -t oodos exit codes",
        ".816": "cl65 -t oodos images"}

def text(label, p, b, c):
    if norm(b, B, True) != norm(c, C, False):
        differ(f"{label}: {WHAT.get(os.path.splitext(p)[1], 'text')}", p)

def objects(label, p, b, c):
    if not p.endswith(".o"):
        return text(label, p, b, c)
    ob, oc = obj(b, B, True), obj(c, C, False)
    if ob is None or oc is None:
        if b != c:
            differ(f"{label}: objects (not ca65's)", p)
        return
    diff = [n for n in ["header"] + SECTIONS + ["line references"] if ob[n] != oc[n]]
    if diff and set(diff) <= LINES:
        differ(f"{label}: objects whose line numbers alone differ", p, notes)
    elif diff:
        differ(f"{label}: objects, in {', '.join(n for n in diff if n not in LINES)}", p)

def warnings(log):
    try:
        return [l for l in open(log, "rb").read().splitlines() if b"arning" in l]
    except FileNotFoundError:
        return []

# the libraries
compare("library", "library libwrk", B + "/tree/libwrk", C + "/tree/libwrk", (".s", ".o"), objects)
compare("library", "library lib/", B + "/tree/lib", C + "/tree/lib", (".cfg",), text)
compare("library", "library members", B + "/out/libx", C + "/out/libx", (".txt", ".o"), objects)
compared["library"] += 1
# (sorted: a parallel build's order varies)
if sorted(norm(l, B, True) for l in warnings(B + "/lib.log")) != \
        sorted(norm(l, C, False) for l in warnings(C + "/lib.log")):
    differ("library build: warnings", "lib.log")
# the corpus
for m in MODES:
    compare("corpus", f"corpus {m}", f"{B}/out/corpus/{m}", f"{C}/out/corpus/{m}", tuple(WHAT), text)
# oodos
if OD:
    for p in ["oofsbin/OOFS.BIN", "ECHO/ECHO.816", "CTEST/CTEST.816", "oofsbin/warnings.txt"]:
        b, c = f"{OD}/base/{p}", f"{OD}/current/{p}"
        if not (os.path.exists(b) and os.path.exists(c)):
            differ("oodos: missing", p)
            continue
        compared["oodos"] += 1
        # (the build folders' names, in any warning)
        if open(b, "rb").read().replace(f"{OD}/base".encode(), b"<out>") != \
                open(c, "rb").read().replace(f"{OD}/current".encode(), b"<out>"):
            differ(f"oodos: {os.path.basename(p)}", p)

# What this run read of each tree: the dependencies cc65 and ca65 reported (the libraries' builds, the corpus), the
# sources compiled, and cfg/'s files copied into lib/
def read_by(side, built):
    tree = side + "/tree"
    roots = [d + "/tree/" for d in built]
    got = set()
    def add(p, cwd):
        p = os.path.normpath(os.path.join(cwd, p))
        for r in roots:
            if p.startswith(r):
                got.add(p[len(r):])
                return
    def deps(f, cwd):
        line = open(f, encoding="latin-1").read().replace("\\\n", " ").split("\n", 1)[0]
        if ":" in line:
            for p in line.split(":", 1)[1].split():
                add(p, cwd)
    for d, _, fs in os.walk(side + "/deps"):
        for f in fs:
            if not f.endswith(".cwd") and os.path.exists(os.path.join(d, f + ".cwd")):
                deps(os.path.join(d, f), open(os.path.join(d, f + ".cwd")).read().strip())
    for d, _, fs in os.walk(side + "/out/corpus"):
        for f in fs:
            if f.endswith((".d", ".ad")):
                deps(os.path.join(d, f), roots[0])
    got.update(open(side + "/out/sources").read().split())
    for d, _, fs in os.walk(tree):
        rel = os.path.relpath(d, tree)
        for f in fs:
            p = os.path.normpath(os.path.join(rel, f))
            if rel == "lib" and f.endswith(".cfg"):
                got.add("cfg/" + f)
    return got

read = read_by(B, [BUILT, B]) | read_by(C, [C])

# gcov's lines and functions, by file: what ran, of the current tree's tools (its .gcda), and which lines hold code,
# of the base's (their .gcno, never run)
CT = C + "/tree"
def gcov(top, ext):
    lines, funcs = {}, {}
    for d, _, fs in os.walk(top + "/wrk"):
        data = sorted(os.path.join(d, f) for f in fs if f.endswith(ext))
        if not data:
            continue
        out = subprocess.run(["gcov", "-t", "--json-format", "-o", d] + data, cwd=top + "/src",
                             capture_output=True, text=True).stdout
        for doc in out.splitlines():
            doc = doc.strip()
            if not doc.startswith("{"):
                continue
            for f in json.loads(doc)["files"]:
                p = os.path.relpath(os.path.normpath(os.path.join(top, "src", f["file"])), top)
                got = lines.setdefault(p, {})
                for l in f["lines"]:
                    got[l["line_number"]] = got.get(l["line_number"], 0) + l["count"]
                funcs.setdefault(p, []).extend((g["start_line"], g["end_line"], g["execution_count"])
                                               for g in f["functions"])
    return lines, funcs
ran_lines, ran_funcs = gcov(CT, ".gcda")
base_lines, _ = gcov(B + "/cov", ".gcno")

# What make ran (--trace), of src/Makefile and libsrc/Makefile: the lines of its rules, and of the defines whose
# $(eval $(call ...)) ran
def make_ran(mk, log):
    try:
        text = open(CT + "/" + mk, encoding="latin-1").read().splitlines()
    except FileNotFoundError:
        return set()
    defines = {}
    for i, l in enumerate(text):
        m = re.match(r"define\s+(\S+)", l)
        if m:
            j = i
            while j < len(text) and not text[j].startswith("endef"):
                j += 1
            defines[m.group(1)] = (i + 1, j + 1)
    used = set()
    def define(name):
        if name in defines and defines[name][0] not in used:
            a, z = defines[name]
            used.update(range(a, z + 1))
            for l in text[a - 1:z]:
                for n in re.findall(r"call\s+([A-Za-z_0-9]+)", l):
                    define(n)
    for n in set(int(x) for x in re.findall(r"^Makefile:(\d+): ", open(C + "/" + log, encoding="latin-1").read(),
                                               re.M)):
        if n > len(text):
            continue
        if "$(eval" in text[n - 1]:
            for name in re.findall(r"call\s+([A-Za-z_0-9]+)", text[n - 1]):
                define(name)
            continue
        a = n
        while a > 1 and text[a - 1].startswith("\t"):
            a -= 1
        z = n
        while z < len(text) and text[z].startswith("\t"):
            z += 1
        used.update(range(a, z + 1))
    return used

MAKE_RAN = {"src/Makefile": make_ran("src/Makefile", "bin.log"),
            "libsrc/Makefile": make_ran("libsrc/Makefile", "lib.log")}

def uncommented(path, make):
    """the file's lines with comments blanked (newlines kept), white space collapsed"""
    try:
        s = open(path, encoding="latin-1").read()
    except FileNotFoundError:
        return None
    if make:
        s = re.sub(r"#[^\n]*", "", s)
    else:
        s = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'',
                   lambda m: m.group(0) if m.group(0)[0] in "\"'" else re.sub(r"[^\n]", " ", m.group(0)), s,
                   flags=re.S)
    return [" ".join(l.split()) for l in s.split("\n")]

# the hunks, by path: (old start, old count, new start, new count)
hunks = {}
path = None
for l in open(hunkfile, encoding="latin-1"):
    if l.startswith("+++ "):
        path = l[4:].strip()
        path = path[2:] if path.startswith("b/") else None
    elif l.startswith("--- ") and path is None:
        pass
    elif l.startswith("@@") and path:
        m = re.match(r"@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", l)
        os_, oc, ns, nc = (int(x) if x is not None else 1 for x in m.groups())
        hunks.setdefault(path, []).append((os_, oc, ns, nc))
    elif l.startswith("diff --git"):
        m = re.match(r"diff --git a/(\S+) b/(\S+)", l)
        path = m.group(2) if m else None
        if path:
            hunks.setdefault(path, [])

def tool_ran(p, make):
    """(covered, reason): each of a tool source's or Makefile's hunks ran, or changed only comments"""
    cur, base = CT + "/" + p, B + "/tree/" + p
    hs = hunks.get(p)
    if hs is None or not hs:                            # new (untracked) or deleted, or no hunks
        if not os.path.exists(cur):
            return False, "deleted"
        n = len(open(cur, encoding="latin-1").read().splitlines())
        hs = [(0, 0, 1, n)]
    nu, bu = uncommented(cur, make), uncommented(base, make)
    lines = ran_lines.get(p, {})
    funcs = ran_funcs.get(p, [])
    old_code = base_lines.get(p, {})
    missed = []
    how = {"ran": 0, "in a function that ran": 0, "comments only": 0}
    for os_, oc, ns, nc in hs:
        new = list(range(ns, ns + nc)) if nc else [ns, ns + 1]
        if nu is not None and bu is not None and \
                [x for x in nu[ns - 1:ns - 1 + nc] if x] == [x for x in bu[os_ - 1:os_ - 1 + oc] if x]:
            how["comments only"] += 1
            continue
        if make:
            if any(x in MAKE_RAN.get(p, ()) for x in new):
                how["ran"] += 1
                continue
        else:
            ex = [x for x in new[:nc] if x in lines] if nc else []
            if any(lines[x] > 0 for x in ex):
                how["ran"] += 1
                continue
            # no code among its lines, here or in the base (a declaration, a brace): the function around it ran
            if not ex and not any(x in old_code for x in range(os_, os_ + oc)):
                inside = [f for f in funcs if any(f[0] <= x <= f[1] for x in new)]
                if inside and any(f[2] > 0 for f in inside):
                    how["in a function that ran"] += 1
                    continue
        missed.append(f"{p}:{ns}" + (f"-{ns + nc - 1}" if nc > 1 else "" if nc else " (deleted lines)"))
    if missed:
        return False, ", ".join(missed)
    return True, f"ran: hunks {len(hs)}/{len(hs)} (" + ", ".join(f"{k} {v}" for k, v in how.items() if v) + ")"

changed = open(changedfile).read().split()
CONTENT = re.compile(r"licenses/|LICENSE$|.*\.md$")
covered, content, uncovered = [], [], []
for p in changed:
    if CONTENT.match(p):
        content.append(p)
    elif re.match(r"src/.*\.[ch]$", p) or p in MAKE_RAN:
        ok, why = tool_ran(p, p in MAKE_RAN)
        (covered if ok else uncovered).append((p, why))
    elif p in read:
        covered.append((p, "read as input"))
    else:
        uncovered.append((p, "not read"))

print(", ".join(f"{n} {v}" for n, v in compared.items() if v or n != "oodos") + " files compared; changed: "
      f"{len(changed)} paths, {len(covered)} covered, {len(content)} content, {len(uncovered)} not covered")
for p, why in covered:
    print(f"  covered: {p}: {why}")
for m in MAPS:
    names = sorted(m["names"])
    print(f"  map {m['text']}: {m['count']} replacements, {len(names)} names: " + " ".join(names[:12]) +
          (" ..." if len(names) > 12 else ""))
for p in content:
    print(f"  content: {p}")
for p, why in uncovered:
    print(f"  not covered: {p}: {why}")
for cls, (n, ex) in sorted(notes.items()):
    print(f"  note: {cls}: {n} (e.g. {ex})")
for cls, (n, ex) in sorted(classes.items()):
    print(f"  {cls}: {n} (e.g. {ex})")
if compared["library"] <= 1 or compared["corpus"] == 0 or (OD and compared["oodos"] == 0):
    print("identity: nothing compared (an error, not SAME)")
    sys.exit(2)
if classes:
    print(f"identity: DIFFERENT ({len(classes)} classes)")
    sys.exit(1)
if uncovered:
    print(f"identity: NOT COVERED ({len(uncovered)} paths)")
    sys.exit(3)
print("identity: SAME")
EOF
rc=$?
set -e
T4=$(date +%s)
echo "ci/identity.sh: base $((T1 - T0)) s ($BASE_HOW), current $((T2 - T1)) s${OD:+, oodos $((T3 - T2)) s}," \
     "compare $((T4 - T3)) s, total $((T4 - T0)) s"
exit $rc
