#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the freestanding library's link check (plans/oodos-kernel-asks.md, ask 1), in a model.
# lib/oocc-free-<model>.lib is for an image with no crt0, no system layer and no heap, so every symbol its modules
# import must be exported by one of them: the model's marker (free/model.s) among them, and MEDIUM's alias for it.
# A module that reaches outside (a crt0 variable, the system layer, OOCLib's stdio or locale, malloc) fails here, by
# name, instead of being pulled in from elsewhere.
# And no module has static data (spec/abi-65816.md 9.7): a member with bytes in any segment but LIBCODE, its code,
# fails, by od65's segment sizes.
# And a program that passes a long long, or a pointer to one, to a variadic function links (oocc#216).
# And a program that calls a function the library leaves out (strtok, strerror, the _s functions but strnlen_s,
# cc65's extras: doc/oodos.md) fails to link against it alone, as does an object of the other model.
#
# Usage: test/oocc/free/link.sh BINDIR [LIBRARY]     LIBRARY: default lib/oocc-free-<model>.lib
# OOCC_MODEL: the model (spec/abi-65816.md 9.1): medium, the default, or large
set -e
case ${OOCC_MODEL:-medium} in
    medium) MODEL= ; MARKERS="__oocc_model_medium __oocc_model_small" ;;
    large) MODEL="--model large" ; MARKERS=__oocc_model_large ;;
    *) echo "$0: OOCC_MODEL is medium or large, not '$OOCC_MODEL'" >&2; exit 2 ;;
esac
[ $# -ge 1 ] && [ $# -le 2 ] || { echo "usage: $0 BINDIR [LIBRARY]" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../../.." && pwd)
LIB=${2:-$R/lib/oocc-free-${OOCC_MODEL:-medium}.lib}
[ -f "$LIB" ] || { echo "no $LIB: build it with make lib" >&2; exit 2; }
LIB=$(cd "$(dirname "$LIB")" && pwd)/$(basename "$LIB")
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-free-link.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

# The members, each one's imports and exports by od65
mkdir "$W/x"
(cd "$W/x" && "$BIN/ar65" x "$LIB" $("$BIN/ar65" t "$LIB"))
syms() { "$BIN/od65" "$1" "$2" | sed -n 's/^ *Name: *"\(.*\)"$/\1/p'; }
: >"$W/exports"
for o in "$W"/x/*.o; do
    syms --dump-exports "$o" >>"$W/exports"
done
sort -u "$W/exports" -o "$W/exports"
for m in $MARKERS; do
    grep -qx "$m" "$W/exports" && ok || bad "nothing in the library exports $m"
done
for o in "$W"/x/*.o; do
    for s in $(syms --dump-imports "$o"); do
        if grep -qx "$s" "$W/exports"; then
            ok
        else
            bad "$(basename "$o") imports $s, which no module of the library exports"
        fi
    done
done
# Static data: no bytes in a segment other than LIBCODE
members=0
for o in "$W"/x/*.o; do
    members=$((members + 1))
    segs=$("$BIN/od65" --dump-segments "$o" | awk '
        /Name:/ { gsub(/"/, "", $2); name = $2 }
        /Size:/ && name != "" { if ($2 != 0 && name != "LIBCODE") printf " %s (%d bytes)", name, $2; name = "" }')
    if [ -z "$segs" ]; then
        ok
    else
        bad "$(basename "$o") has static data or code outside LIBCODE:$segs"
    fi
done
[ "$members" -eq "$(ls "$W"/x | wc -l)" ] && [ "$members" -gt 0 ] && ok || bad "no members examined"
echo "link (${OOCC_MODEL:-medium}): $members modules examined, $(wc -l <"$W/exports" | tr -d ' ') exports"

# A function left out: a program calling strtok links against the library alone only if strtok came from it
if [ -z "$2" ]; then
    printf '#include <string.h>\nchar s[] = "a b";\nint start (void) { return strtok (s, " ") != 0; }\n' >"$W/out.c"
    printf 'MEMORY { M: start = $010000, size = $10000, file = %%O; }\nSEGMENTS { CODE: load = M, type = ro; LIBCODE: load = M, type = ro; RODATA: load = M, type = ro; DATA: load = M, type = rw; BSS: load = M, type = bss; }\n' >"$W/out.cfg"
    # shellcheck disable=SC2086 # MODEL is words
    "$BIN/cc65" $MODEL -O -I "$R/include" -o "$W/out.s" "$W/out.c"
    "$BIN/ca65" -o "$W/out.o" "$W/out.s"
    if "$BIN/ld65" -C "$W/out.cfg" -o "$W/out.bin" "$W/out.o" "$LIB" >"$W/out.log" 2>&1; then
        bad "a call to strtok linked against the library alone"
    elif grep -q "_strtok" "$W/out.log"; then
        ok
    else
        bad "a call to strtok failed to link, but not for strtok"
        cat "$W/out.log"
    fi
    # oocc#216: a long long, and a pointer to one, passed to a variadic function link against the library alone: the
    # compiler's imports of printf's and scanf's 64-bit conversions (design D5) are met by free/llhooks.s
    printf 'long log2 (int f, ...);\nint start (void) { long long v = 5; return (int) log2 (1, v, &v); }\nlong log2 (int f, ...) { return f; }\n' >"$W/ll.c"
    # shellcheck disable=SC2086 # MODEL is words
    "$BIN/cc65" $MODEL -O -I "$R/include" -o "$W/ll.s" "$W/ll.c"
    "$BIN/ca65" -o "$W/ll.o" "$W/ll.s"
    if ! grep -q 'forceimport.*__ooclib_print_ll' "$W/ll.s" || ! grep -q 'forceimport.*__ooclib_scan_ll' "$W/ll.s"; then
        bad "a long long and a pointer to one passed to a variadic function didn't import __ooclib_print_ll and _scan_ll"
    elif "$BIN/ld65" -C "$W/out.cfg" -o "$W/ll.bin" "$W/ll.o" "$LIB" >"$W/ll.log" 2>&1; then
        ok
    else
        bad "a long long passed to a variadic function didn't link against the library alone"
        cat "$W/ll.log"
    fi
    # The other model's object: refused by its marker, which this library doesn't export (spec/abi-65816.md 9.1)
    case ${OOCC_MODEL:-medium} in
        medium) OTHER="--model large" ; OMARK=__oocc_model_large ;;
        large) OTHER= ; OMARK=__oocc_model_medium ;;
    esac
    printf '#include <string.h>\nchar s[] = "ab";\nint start (void) { return strlen (s); }\n' >"$W/mix.c"
    # shellcheck disable=SC2086 # OTHER is words
    "$BIN/cc65" $OTHER -O -I "$R/include" -o "$W/mix.s" "$W/mix.c"
    "$BIN/ca65" -o "$W/mix.o" "$W/mix.s"
    if "$BIN/ld65" -C "$W/out.cfg" -o "$W/mix.bin" "$W/mix.o" "$LIB" >"$W/mix.log" 2>&1; then
        bad "an object of the other model linked against the library"
    elif grep -q "$OMARK" "$W/mix.log"; then
        ok
    else
        bad "an object of the other model failed to link, but not for its marker, $OMARK"
        cat "$W/mix.log"
    fi
fi

echo "link (${OOCC_MODEL:-medium}): $pass passed, $fail failed"
[ $fail -eq 0 ]
