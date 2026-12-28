# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
"""What a branch's changes choose to run, by ci/test-map.txt (`ci/check.sh changed` runs it).

    python3 -I ci/test_map.py select [BASE] [--commit REV] [--map REV]
    python3 -I ci/test_map.py check [--commit REV]
    python3 -I ci/test_map.py names NAME...

select: the paths that differ from the merge base of BASE (default origin/main) choose the steps. Without --commit,
the working tree is compared, untracked files too; with --commit REV, REV as committed is compared with the merge base
of BASE and REV (ci/check.sh passes HEAD, since it checks the commit; a recorded branch's tip, to see what it chose).
Each changed path and its choice go to stderr; stdout is one line, `steps NAME...` (`steps` alone: the quick steps
only). A changed path with no rule exits 1: it never means "nothing to run".

names: the names given are the map's (ci/check.sh's steps, run816, profile, none, full; NAME@MODEL for a step in MODEL):
stdout is select's line, `steps NAME...`, for `ci/check.sh NAME...`, which runs named steps with no history. A name that
is none of them exits 1 and says which: a named step is never skipped. check.sh is read from the working tree.

check: every tracked path and every untracked one not ignored (with --commit REV, REV's tree instead) matches a rule,
and every name a rule gives is one of ci/check.sh's (its `when GROUP SUITE` lines name both), run816, profile, none or
full (everything, as with no argument). A name may carry a model, NAME@MODEL: NAME's steps in that model alone (a
`when` line's model is its command's OOCC_MODEL=MODEL); it must name a step that runs in MODEL. Each `when` line's group
must be one of GROUPS, and each suite chosen by some rule (in some model, or in every one).

The map and check.sh are read from the working tree, or from REV with --map REV (select) or --commit REV (check).
"""
import fnmatch
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAP, CHECK = "ci/test-map.txt", "ci/check.sh"
# check.sh's choosable steps: `when GROUP SUITE COMMAND...`, and a step's model: OOCC_MODEL=MODEL in its command
WHEN = re.compile(r"^\s*when ([\w-]+) ([\w-]+) (.*)$", re.M)
MODEL = re.compile(r"\bOOCC_MODEL=(\w+)")
# the groups a `when` line may name; its suite is a test folder's own (or the group again)
GROUPS = {"asm", "native", "diff", "oo2", "oodos", "oodos-suites"}
EXTRA = {"run816", "profile", "none", "full"}


def git(*args):
    r = subprocess.run(["git", "-c", "safe.directory=*", "-C", str(ROOT), *args], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"test_map: git {' '.join(args)}: {r.stderr.strip()}")
    return r.stdout


def read(path, rev):
    return git("show", f"{rev}:{path}") if rev else (ROOT / path).read_text(encoding="utf-8")


def rules(rev):
    table = []
    for line in read(MAP, rev).splitlines():
        if line.strip() and not line.lstrip().startswith("#"):
            pat, *names = line.split()
            table.append((pat, names))
    return table


def rule_for(path, table):
    """The first rule whose pattern matches: a pattern ending in / is a folder, any other a glob over the whole path."""
    for pat, names in table:
        if path.startswith(pat) if pat.endswith("/") else fnmatch.fnmatchcase(path, pat):
            return names
    return None


def whens(rev):
    """check.sh's `when` lines: (group, suite, model), the model None for a step in no model's runs"""
    out = []
    for group, suite, rest in WHEN.findall(read(CHECK, rev)):
        m = MODEL.search(rest)
        out.append((group, suite, m.group(1) if m else None))
    return out


def known(rev):
    """the names the map may give: each group and suite, and NAME@MODEL for those with a step in MODEL"""
    names = set(EXTRA)
    for group, suite, model in whens(rev):
        names |= {group, suite}
        if model:
            names |= {f"{group}@{model}", f"{suite}@{model}"}
    return names


def paths_of(*args):
    """git's paths, NUL-separated, so none is quoted."""
    return [p for p in git(*args, "-z").split("\0") if p]


def select(base, rev, maprev):
    table = rules(maprev)
    mb = git("merge-base", base, rev or "HEAD").strip()
    if rev:
        paths = set(paths_of("diff", "--name-only", "--no-renames", mb, rev))
        what = f"{rev} as committed"
    else:
        paths = set(paths_of("diff", "--name-only", "--no-renames", mb))
        paths |= set(paths_of("ls-files", "--others", "--exclude-standard"))
        what = "the working tree"
    print(f"test_map: {what}, against {base}'s merge base {mb[:9]}: {len(paths)} path(s) changed", file=sys.stderr)
    chosen, bad = set(), []
    for p in sorted(paths):
        names = rule_for(p, table)
        if names is None:
            bad.append(p)
            continue
        print(f"  {p}: {' '.join(names)}", file=sys.stderr)
        chosen |= set(names) - {"none"}
    if bad:
        sys.exit(f"test_map: no rule in {MAP} for: {' '.join(bad)}")
    unknown = chosen - known(maprev)
    if unknown:
        sys.exit(f"test_map: {MAP} names no step of {CHECK}: {' '.join(sorted(unknown))}")
    # NAME in every model covers NAME@MODEL
    chosen = {n for n in chosen if n.split("@")[0] == n or n.split("@")[0] not in chosen}
    print("steps", *sorted(chosen))


def names(given):
    unknown = [n for n in given if n not in known(None)]
    if unknown:
        sys.exit(f"test_map: no step of {CHECK} is named: {' '.join(unknown)} (the names: {' '.join(sorted(known(None)))})")
    chosen = set(given) - {"none"}
    chosen = {n for n in chosen if n.split("@")[0] == n or n.split("@")[0] not in chosen}
    print("steps", *sorted(chosen))


def check(rev):
    table, names, bad = rules(rev), known(rev), []
    if rev:
        paths = paths_of("ls-tree", "-r", "--name-only", rev)
    else:
        paths = paths_of("ls-files") + paths_of("ls-files", "--others", "--exclude-standard")
    bad += [f"no rule for {p}" for p in paths if rule_for(p, table) is None]
    bad += [f"{pat}: {n} is no step of {CHECK}" for pat, ns in table for n in ns if n not in names]
    bad += [f"{pat}: chooses nothing (none, if nothing runs it)" for pat, ns in table if not ns]
    ws = whens(rev)
    bad += [f"{CHECK}: `when {g} {s}`: {g} is no group ({' '.join(sorted(GROUPS))})"
            for g, s, _ in ws if g not in GROUPS]
    named = {n.split("@")[0] for _, ns in table for n in ns}
    bad += [f"{CHECK}: suite {s} is chosen by no rule" for s in sorted({s for _, s, _ in ws} - GROUPS - named)]
    for b in bad:
        print(f"test_map: {b}")
    if not bad:
        print(f"test_map: {len(paths)} paths, {len(table)} rules: every path has a rule, every name a step")
    sys.exit(1 if bad else 0)


def option(argv, name):
    if name not in argv:
        return argv, None
    k = argv.index(name)
    if k + 1 >= len(argv):
        sys.exit(__doc__)
    return argv[:k] + argv[k + 2:], argv[k + 1]


def main(argv):
    argv, rev = option(argv, "--commit")
    argv, maprev = option(argv, "--map")
    if argv[:1] == ["select"] and len(argv) <= 2:
        select(argv[1] if len(argv) == 2 else "origin/main", rev, maprev)
    elif argv == ["check"] and maprev is None:
        check(rev)
    elif argv[:1] == ["names"] and len(argv) > 1 and rev is None and maprev is None:
        names(argv[1:])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
