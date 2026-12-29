#!/bin/sh
# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: <oodos.h> beside oodos's os.h (plans/oodos-kernel-asks.md, ask 2). Both name OODOS's functions and their
# constants; oocc's header spells each macro they share as os.h does, token for token, so a program may include
# both, in either order. os.h is the pinned oodos's (util/run816/oodos.pin, by ci/fetch-pin.sh), so a later change
# on either side shows here.
#
# - Every macro <oodos.h> defines is in the pin's os.h, but for PENDING: names <oodos.h> has ahead of the pin's os.h.
#   The pin (a797e0e) is past S12f, so its os.h has all 68, the memory calls among them; PENDING holds OODOS 2.3's
#   PROC_STDIO and its constants (isatty's), which oodos's main has, spelled as here, and the pin doesn't yet; and
#   OODOS 2.14's PROC_PATH, PROC_ENVGET, PROC_ENVSET, PROC_ENVLIST and the environment's limits (oocc#158), which
#   oodos-2.14's os.h has, spelled as here. A name in PENDING that the pin has is checked with the rest. OWN holds
#   oocc's own macros, which aren't OODOS's names (oodos_a and oodos_x, 1.15's, oocc#254).
# - A program including both, each order, compiles by cl65 -t oodos with warnings as errors (-W error): a macro
#   spelled differently is "Macro redefinition is not identical".
# - Their values are equal: each shared macro's value from <oodos.h>, kept in an enumerator, is compared with
#   os.h's by _Static_assert.
#
# Usage: test/oodos/osh.sh BINDIR
set -e
[ $# -eq 1 ] || { echo "usage: $0 BINDIR" >&2; exit 2; }
BIN=$(cd "$1" && pwd)
H=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$H/../.." && pwd)
OODOS=$(sh "$R/ci/fetch-pin.sh" oodos)
OSINC=$OODOS/oodos2/include
OODOSH=$R/include/oodos.h
PENDING="PROC_STDIO SIF_IN SIF_OUT SIF_ERR PROC_CONSOLE PROC_PATH PROC_ENVGET PROC_ENVSET PROC_ENVLIST"
PENDING="$PENDING ENV_MAX ENV_NAME_MAX ENV_VALUE_MAX"
# oocc's own macros, which aren't OODOS's names: oodos_a and oodos_x, over __oodos_a() and __oodos_x() (oocc#254)
OWN="oodos_a oodos_x"
W=$(mktemp -d "${TMPDIR:-/tmp}/oocc-osh.XXXXXX")
trap 'rm -rf "$W"' EXIT
pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { echo "FAIL: $*"; fail=$((fail + 1)); }

names() { sed -n 's/^#[[:space:]]*define[[:space:]]\{1,\}\([A-Za-z_][A-Za-z0-9_]*\)[[:space:]].*/\1/p' "$1" | sort -u; }
names "$OODOSH" >"$W/oodos.names"
names "$OSINC/os.h" >"$W/os.names"
comm -12 "$W/oodos.names" "$W/os.names" >"$W/shared"
missing=$(comm -23 "$W/oodos.names" "$W/os.names")
for n in $missing; do
    case " $PENDING $OWN " in
        *" $n "*) ;;
        *) bad "<oodos.h> defines $n, which the pinned os.h doesn't" ;;
    esac
done
[ -s "$W/shared" ] && ok || bad "no macro shared with os.h"
echo "osh: $(wc -l <"$W/shared" | tr -d ' ') macros shared with the pinned os.h, $(echo $missing | wc -w | tr -d ' ') pending"

# compile NAME FILE: cl65 -t oodos, warnings as errors, both include folders
compile() {
    if "$BIN/cl65" -t oodos -c -W error -I "$OSINC" -o "$W/$1.o" "$2" >"$W/$1.log" 2>&1; then
        ok
    else
        bad "$1 doesn't compile"
        cat "$W/$1.log"
    fi
}

printf '#include <oodos.h>\n#include <os.h>\nunsigned fn (void) { return OS_EXIT; }\n' >"$W/first.c"
printf '#include <os.h>\n#include <oodos.h>\nunsigned fn (void) { return OS_EXIT; }\n' >"$W/second.c"
compile oodos-first "$W/first.c"
compile os-first "$W/second.c"

# The values: <oodos.h>'s in enumerators, its macros undefined, then os.h's compared with them
{
    echo '#include <oodos.h>'
    echo 'enum {'
    while read -r n; do echo "    v_$n = $n,"; done <"$W/shared"
    echo '    v_end };'
    while read -r n; do echo "#undef $n"; done <"$W/shared"
    echo '#include <os.h>'
    while read -r n; do echo "_Static_assert (v_$n == $n, \"$n differs\");"; done <"$W/shared"
    echo 'int main (void) { return 0; }'
} >"$W/values.c"
compile values "$W/values.c"

echo "osh: $pass passed, $fail failed"
[ $fail -eq 0 ]
