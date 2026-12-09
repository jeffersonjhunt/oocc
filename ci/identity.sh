#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ci/identity.sh: does this tree produce the same output as a base commit? A developer tool for a unit whose claim is
# "no output change" (plans/testing-after-1.0.md, answer 2), not a step of ci/check.sh.
#
# Usage: ci/identity.sh BASE [--head] [--map OLD=NEW]... [--oodos PATH [--oodos-ref REF]] [--oofs PATH]
#                       [--cache DIR] [-j N] [--keep]
#   BASE         the commit to compare with (main, a sha, ...)
#   --head       compare the committed HEAD (default: the working tree, tracked and untracked files, not ignored)
#   --map O=N    read O as N in the base's output and file names, for a rename (repeatable, applied in order)
#   --oodos PATH also oodos's OOFS.BIN, ECHO.816 and CTEST.816, built by its tools/toolchain/oocc.sh with each
#                build: XDG_CACHE_HOME in the work folder, where OOCC_PIN=identity is a link to the base's build,
#                then to this tree's. PATH is copied first (`git archive` of REF, default HEAD, if it is a git
#                checkout) and never written; oofs comes from --oofs (default ~/workspace/oofs) at the copy's OOFS_PIN.
#   --cache DIR  where the base is built, in DIR/<full sha>, and kept for later runs (default:
#                ${TMPDIR:-/tmp}/oocc-identity; or OOCC_IDENTITY_CACHE)
#   -j N         parallel jobs (default: the CPU count)
#   --keep       keep the work folder (the current tree's build and the oodos copies) afterwards
#
# Both trees are built (make bin, make lib) outside this checkout, which it never writes. Compared: the libraries
# (libwrk's .s and .o, lib/'s .cfg, each .lib's members and their objects, the library build's warnings); test/corpus
# val, ref and misc and test/oocc's C sources, each tree's own, by `cc65 [--data-model large] [-O] -I include` in four
# modes (small, small -O, large, large -O): assembly, messages and exit codes; with --oodos, the three programs and
# OOFS's warnings.txt. An object's build metadata is not compared: its assembly time, its files' times and sizes, and
# the tree's path in its strings (two builds of one tree differ in these alone).
#
# It prints one line per class of difference, with a count and an example, then `identity: SAME` (exit 0) or
# `identity: DIFFERENT (<n> classes)` (exit 1). A usage or build error, or nothing compared, exits 2.

set -e
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
MODES="small small-O large large-O"
# the cache's form: a cached base made by another form is built again
FORM=identity-2

# Internal: --compile TREE OUT FILE...: each FILE (relative to TREE) compiled in each mode, into OUT/MODE/FILE.s,
# .msg (stdout and stderr) and .rc (the exit code)
if [ "${1:-}" = --compile ]; then
    tree=$2 out=$3
    shift 3
    cd "$tree"
    for f in "$@"; do
        for m in $MODES; do
            case $m in
                small) a= ;;
                small-O) a=-O ;;
                large) a="--data-model large" ;;
                large-O) a="--data-model large -O" ;;
            esac
            o=$out/$m/$f
            mkdir -p "${o%/*}"
            set +e
            # shellcheck disable=SC2086 # a is words
            bin/cc65 $a -I include -o "$o.s" "$f" >"$o.msg" 2>&1
            echo $? >"$o.rc"
            set -e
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

# build TREE LOGDIR: make bin, make lib (its own log: its warnings are compared, so each command's output is kept
# whole, not interleaved with another's). A failed build is kept.
build() {
    for g in bin lib; do
        make -C "$1" -j"$J" --output-sync=target $g QUIET=1 "BUILD_ID=Git identity" >"$2/$g.log" 2>&1 && continue
        tail -20 "$2/$g.log" >&2
        KEEP=1
        trap - EXIT
        die "make $g failed (the log, kept: $2/$g.log)"
    done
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
    xargs -P "$J" -n 16 sh "$SELF" --compile "$t" "$o/corpus" <"$o/sources" || die "$t: the compiles didn't run"
    for l in "$t"/lib/*.lib; do
        [ -f "$l" ] || continue
        n=$(basename "$l" .lib)
        mkdir -p "$o/libx/$n"
        "$t/bin/ar65" t "$l" >"$o/libx/$n/members.txt"
        # shellcheck disable=SC2046 # the member names are words
        (cd "$o/libx/$n" && "$t/bin/ar65" x "$l" $(cat members.txt))
    done
}

# The base: built once per sha, beside its final place, then moved there (two runs at once never share a half-built one)
B=$CACHE/$SHA
if [ "$(cat "$B/.identity" 2>/dev/null)" = "$FORM" ]; then
    BASE_HOW=cached
else
    mkdir -p "$CACHE"
    rm -rf "$B"
    nb=$(mktemp -d "$CACHE/$SHA.XXXXXX")
    trap 'rm -rf "$nb"' EXIT
    mkdir "$nb/tree"
    # (built here, then moved: its objects' strings name this folder)
    echo "$nb" >"$nb/.builtat"
    git -C "$ROOT" archive "$SHA" | tar -x -C "$nb/tree"
    echo "ci/identity.sh: building the base, $SHA, in $B"
    build "$nb/tree" "$nb"
    outputs "$nb"
    echo "$FORM" >"$nb/.identity"
    if ! mv -T "$nb" "$B" 2>/dev/null; then
        [ "$(cat "$B/.identity" 2>/dev/null)" = "$FORM" ] || die "can't put the base at $B"
        rm -rf "$nb"
    fi
    trap - EXIT
    BASE_HOW=built
fi
T1=$(date +%s)

# The current tree, in a work folder
mkdir -p "$CACHE"
W=$(mktemp -d "$CACHE/current.XXXXXX")
cleanup() {
    [ -d "$W" ] || return 0
    if [ "$KEEP" = 1 ]; then echo "kept: $W"; else chmod -R u+w "$W" 2>/dev/null; rm -rf "$W"; fi
}
trap cleanup EXIT
trap 'exit 2' INT TERM
C=$W/current
mkdir -p "$C/tree"
if [ "$HEAD" = 1 ]; then
    WHAT="HEAD ($(git -C "$ROOT" rev-parse --short HEAD))"
    git -C "$ROOT" archive HEAD | tar -x -C "$C/tree"
else
    WHAT="the working tree (HEAD $(git -C "$ROOT" rev-parse --short HEAD), its tracked and untracked files)"
    # what git would see, but for tracked files deleted here
    git -C "$ROOT" ls-files -z -co --exclude-standard |
        python3 -I -c 'import os, sys
r = sys.argv[1]
for p in sys.stdin.buffer.read().split(b"\0"):
    if p and os.path.lexists(os.path.join(r.encode(), p)):
        sys.stdout.buffer.write(p + b"\0")' "$ROOT" |
        tar -C "$ROOT" --null -T - -cf - | tar -x -C "$C/tree"
fi
echo "ci/identity.sh: $WHAT against $SHA (base $BASE_HOW)"
build "$C/tree" "$C"
outputs "$C"
T2=$(date +%s)

# oodos's three programs, by its oocc.sh, from a copy, with each build put where oocc.sh looks for OOCC_PIN's
OD=
if [ -n "$OODOS" ]; then
    OD=$W/oodos
    mkdir -p "$OD/src" "$OD/oofs" "$OD/xdg/oodos"
    if [ -n "$OODOS_REF" ] || [ -d "$OODOS/.git" ] || [ -f "$OODOS/.git" ]; then
        git -c safe.directory='*' -C "$OODOS" archive "${OODOS_REF:-HEAD}" | tar -x -C "$OD/src" ||
            die "no ${OODOS_REF:-HEAD} in $OODOS"
    else
        cp -R "$OODOS/." "$OD/src"
    fi
    [ -f "$OD/src/tools/toolchain/oocc.sh" ] || die "$OODOS${OODOS_REF:+ at $OODOS_REF}: no tools/toolchain/oocc.sh"
    pin=$(sed -n 's/^set(OOFS_PIN \([0-9a-f]*\))$/\1/p' "$OD/src/test/oo2/CMakeLists.txt")
    [ -n "$pin" ] || die "$OODOS: no OOFS_PIN in test/oo2/CMakeLists.txt"
    git -c safe.directory='*' -C "$OOFS_REPO" archive "$pin" | tar -x -C "$OD/oofs" || die "no oofs $pin in $OOFS_REPO"
    chmod -R a-w "$OD/src" "$OD/oofs"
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
            oc prog816 "$o/$n" $n "$f" ||
                { tail -20 "$o/log" >&2; die "oodos's $n.816 by the $s didn't build"; }
        done
    done
fi
T3=$(date +%s)

# The comparison
printf '%s' "$MAPS" >"$W/maps"
set +e
python3 -I - "$B" "$C" "$W/maps" "$OD" <<'EOF'
import os, sys

B, C, mapfile, OD = sys.argv[1:5]
MAPS = [l.split("=", 1) for l in open(mapfile).read().splitlines() if l]
MODES = ["small", "small-O", "large", "large-O"]

# where the base was built (it was moved to B afterwards)
BUILT = open(B + "/.builtat").read().strip() if os.path.exists(B + "/.builtat") else B

def norm(data, side, mapped):
    """text, with the side's folders as <tree> and <side>, and the maps applied to the base's"""
    s = data.decode("latin-1")
    for d in ([BUILT, B] if side == B else [side]):
        s = s.replace(d + "/tree", "<tree>").replace(d, "<side>")
    if mapped:
        s = mapped_text(s)
    return s

def mapped_text(s):
    for o, n in MAPS:
        s = s.replace(o, n)
    return s

mapname = mapped_text

def var(b, i):
    v = sh = 0
    while True:
        c = b[i]
        i += 1
        v |= (c & 0x7F) << sh
        sh += 7
        if not c & 0x80:
            return v, i

SECTIONS = ["options", "files", "segments", "imports", "exports", "debug symbols", "line infos", "strings",
            "assertions", "scopes", "spans"]

def obj(data, side, mapped):
    """an object, its build metadata set aside: each section, by name. None if it isn't one"""
    if len(data) < 96 or data[:4] != b"\x55\x7a\x6e\x61":
        return None
    w = [int.from_bytes(data[8 + 4 * k:12 + 4 * k], "little") for k in range(22)]
    sec = {n: data[w[2 * k]:w[2 * k] + w[2 * k + 1]] for k, n in enumerate(SECTIONS)}
    out = {"header": data[4:8]}
    for n, b in sec.items():
        out[n] = b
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
compared = {"library": 0, "corpus": 0, "oodos": 0}
notes = {}

def differ(cls, example):
    c = classes.setdefault(cls, [0, example])
    c[0] += 1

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
    bs = {mapname(p): f for p, f in walk(btop, exts).items()}
    cs = walk(ctop, exts)
    for p in sorted(set(bs) | set(cs)):
        if p not in cs:
            differ(f"{label}: only in the base", p)
            continue
        if p not in bs:
            differ(f"{label}: only in the current tree", p)
            continue
        compared[area] += 1
        b = open(bs[p], "rb").read()
        c = open(cs[p], "rb").read()
        kind(label, p, b, c)

def text(label, p, b, c):
    if norm(b, B, True) != norm(c, C, False):
        what = {".s": "assembly", ".msg": "messages", ".rc": "exit codes", ".cfg": "configurations",
                ".txt": "member lists"}.get(os.path.splitext(p)[1], "text")
        differ(f"{label}: {what}", p)

def objects(label, p, b, c):
    if not p.endswith(".o"):
        return text(label, p, b, c)
    ob, oc = obj(b, B, True), obj(c, C, False)
    if ob is None or oc is None:
        if b != c:
            differ(f"{label}: objects (not ca65's)", p)
        return
    diff = [n for n in ["header"] + SECTIONS if ob[n] != oc[n]]
    seg = [x["segments"].decode("latin-1") for x in (ob, oc)]
    if diff == ["segments"] and MAPS and mapped_text(seg[0]) == seg[1]:
        notes.setdefault(f"{label}: objects whose code or data is the same only once mapped", [0, p])[0] += 1
        return
    if diff:
        differ(f"{label}: objects, in {', '.join(diff)}", p)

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
    compare("corpus", f"corpus {m}", f"{B}/out/corpus/{m}", f"{C}/out/corpus/{m}", (".s", ".msg", ".rc"), text)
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

print("compared: " + ", ".join(f"{n} {v}" for n, v in compared.items() if v or n != "oodos") + " files")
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
print("identity: SAME")
EOF
rc=$?
set -e
T4=$(date +%s)
echo "ci/identity.sh: base $((T1 - T0)) s ($BASE_HOW), current $((T2 - T1)) s${OD:+, oodos $((T3 - T2)) s}," \
     "compare $((T4 - T3)) s, total $((T4 - T0)) s"
exit $rc
