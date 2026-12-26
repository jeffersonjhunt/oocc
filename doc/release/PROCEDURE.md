# How an oocc release is made

A release is an annotated tag on main and the source it names, with its notes on the tag's Gitea release and an
entry in CHANGELOG.md. There are no prebuilt binaries and nothing is uploaded ([plans/release-1.0.md](https://github.com/jeffersonjhunt/oocc/blob/7d6b536d21499b7aa7a32212ed7e109443cd38d5/plans/release-1.0.md), the owner's answers). The repository is Gitea's
`jeffersonjhunt/oocc`; nothing goes to GitHub. `<version>` below is the new version, e.g. `1.0.1`.

## On a branch: the release commit

- [ ] A branch off main, e.g. `release/<version>`.
- [ ] **The version:** `VER_MAJOR`, `VER_MINOR` and `VER_PATCH` in `src/common/version.c` (`ci/check-banner.sh`
      reads it from there). Then what states the current version: README.md (the banner), and
      doc/guide/cc65.md (`__OOCC__`) and doc/guide/ca65.md (`.VERSION`), whose examples give the number
      (major × 0x1000 + minor × 0x100 + patch: 1.0.0 is `0x1000`). `grep` the tree for the old
      version as text and as a number.
- [ ] **The notes:** `tools/changelog.sh <version> [<date>]` gathers changelog.d/'s fragments into CHANGELOG.md
      under the version's heading, by issue number, and removes them (the date given, or `SOURCE_DATE_EPOCH`'s
      day: never the clock); then the version's summary paragraph, under the heading, by hand; and the release's
      notes, for its Gitea release: what changed since the last release, what is gone, every user-visible rename
      (old and new), what a user of the last release (oodos) must change, the known limits, and how to build it.
- [ ] **A fresh tree builds:** from `git archive HEAD` in a scratch folder, `make -j8 bin lib` exits 0.
- [ ] Each change its own commit; the branch pushed to origin.

## The release check

On the branch's final commit, the full check, once on each architecture, one at a time, each through the oocs
repository's `tools/gate.sh`, which holds the machine's one gate lock:

```
<oocs>/tools/gate.sh LOG sh ci/check.sh                                       # here (arm64)
<oocs>/tools/gate.sh LOG sh ci/remote.sh <user>@<x86-64 host>                 # x86-64
```

- [ ] Both print `=== oocc ci PASSED: <sha> on <arch> (<time>)`, for the same `<sha>` (aarch64 and x86_64); the two
      lines are recorded in the release's pull request.
- [ ] Any failure stops the release: it is reported, and fixed on the branch, and both checks run again.

## The merge and the tag, on the owner's word

- [ ] A pull request from `release/<version>` to main; `main` is protected, and the owner merges it.
- [ ] An annotated tag on that merge commit, pushed to origin:

  ```
  git tag -a oocc-<version> -m "oocc <version>" <merge commit>
  git push origin oocc-<version>
  ```

  The tag is `oocc-<version>`, never `v<version>`, which would sit beside upstream cc65's `V2.x` tags.
- [ ] The notes published as the Gitea release on that tag.
- [ ] main stays at `<version>` until the next release commit sets the next one; there is no `-dev` suffix. The
      banner's `Git <sha>` tells builds apart.

## After the tag

- [ ] **oodos is told, through the owner:** the tag and its notes (the section on what oodos must change), for its
      pin move.
