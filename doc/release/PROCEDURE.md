# How an oocc release is made

A release is an annotated tag on main and the source it names, and its entry in CHANGELOG.md. There are no prebuilt
binaries and nothing is uploaded: oocc reaches developers inside the OO-2 SDK, so an SDK follows the release. The
repository is Gitea's `jeffersonjhunt/oocc`; nothing goes to GitHub. It has no Gitea release until a Friday publish,
when its notes are posted. The oocs repository's `docs/releases.md` (its section 4) is the order across the
repositories; this is oocc's part of it. `<version>` below is the new version, e.g. `1.0.1`.

## On a branch: three commits

On the owner's word, a branch `release/<version>` off main, in three commits:

- [ ] **The version:** `VER_MAJOR`, `VER_MINOR` and `VER_PATCH` in `src/common/version.c` (`ci/check-banner.sh`
      reads it from there). Then what states the current version: README.md (the banner), and
      doc/guide/cc65.md (`__OOCC__`) and doc/guide/ca65.md (`.VERSION`), whose examples give the number
      (major × 0x1000 + minor × 0x100 + patch: 1.0.0 is `0x1000`). `grep` the tree for the old
      version as text and as a number.
- [ ] **`util/bench/ledger.json`**, written by `bench.py ledger` at that commit, each figure that moved explained
      (reported, not pinned).
- [ ] **The record:** `tools/changelog.sh <version> YYYY-MM-DD`, always with the release's date, gathers
      changelog.d/'s fragments into CHANGELOG.md under the version's heading, by issue number, and removes them in
      the same commit (`SOURCE_DATE_EPOCH`, which it reads when no date is given, is for the tests and reproducible
      runs: the gate tool sets it to its fixed test time). Then the version's summary paragraph, under the heading,
      by hand, and the README's status.
- [ ] **A fresh tree builds:** from `git archive HEAD` in a scratch folder, `make -j8 bin lib` exits 0.
- [ ] Each change its own commit; the branch pushed to origin.

## The gate

- [ ] **One gate**, on the branch's final commit: the steps `ci/check.sh changed --list` chooses,
      on the fleet's Actions runner (`forge.py gate start oocc ... --args "STEP..."`, as AGENTS.md's "Testing"
      says). If the runner is down, the owner is told. It prints
      `=== oocc ci (changed: ...) PASSED: <sha> on <arch> (<time>)`; the line is recorded in the release's pull
      request.
- [ ] Any failure stops the release: it is reported, fixed on the branch, and the gate runs again.

## The merge and the tag, on the owner's word

- [ ] A pull request "oocc <version>" from `release/<version>` to main; `main` is protected, and the owner merges it.
- [ ] An annotated tag on that merge commit, pushed to origin:

  ```
  git tag -a oocc-<version> -m "oocc <version>" <merge commit>
  git push origin oocc-<version>
  ```

  The tag is `oocc-<version>`, never `v<version>`, which would sit beside upstream cc65's `V2.x` tags.
- [ ] main stays at `<version>` until the next release commit sets the next one; there is no `-dev` suffix. The
      banner's `Git <sha>` tells builds apart.

## After the tag

- [ ] **An SDK follows** (oocs's `docs/releases.md`, section 5), and oodos is told, through the owner: the tag and
      what oodos must change, for its pin move.
- [ ] **At the Friday publish**, the notes go on the tag's Gitea release: what changed since the last release, what
      is gone, every user-visible rename (old and new), what a user of the last release (oodos) must change, the
      known limits, and how to build it.
