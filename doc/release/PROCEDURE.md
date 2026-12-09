# How an oocc release is made

A release is an annotated tag on main and the source it names, with its notes in this folder. There are no prebuilt
binaries and nothing is uploaded (plans/release-1.0.md, the owner's answers). The repository is Gitea's
`jeffersonjhunt/oocc`; nothing goes to GitHub. `<version>` below is the new version, e.g. `1.0.1`.

## On a branch: the release commit

- [ ] A branch off main, e.g. `release/<version>`.
- [ ] **The version:** `VER_MAJOR`, `VER_MINOR` and `VER_PATCH` in `src/common/version.c`, and `VERSION` in
      `ci/check-banner.sh`. Then what states the current version: README.md and BRIEF.md (the banner), and
      doc/guide/cc65.md (`__OOCC__`) and doc/guide/ca65.md (`.VERSION`), whose examples give the number
      (major × 0x1000 + minor × 0x100 + patch: 1.0.0 is `0x1000`). `grep` the tree, plans/ aside, for the old
      version as text and as a number.
- [ ] **The notes:** `doc/release/<version>.md`: what changed since the last release, what is gone, every
      user-visible rename (old and new), what a user of the last release (oodos) must change, the known limits,
      and how to build it. Link it from README.md.
- [ ] **A fresh tree builds:** from `git archive HEAD` in a scratch folder, `make -j8 bin lib` exits 0.
- [ ] Each change its own commit; the branch pushed to origin.

## The release check

On the branch's final commit, the full check, once on each architecture, one host at a time, under the gate locks:

```
flock <scratch>/gate-local.lock sh ci/check.sh                                # here (arm64)
flock <scratch>/gate-remote.lock sh ci/remote.sh jhunt@ren.tworivers          # x86-64
```

- [ ] Both print `=== oocc ci PASSED: <sha> on <arch> (<time>)`, for the same `<sha>` (aarch64 and x86_64); the two
      lines are recorded in the release's plan.
- [ ] Any failure stops the release: it is reported, and fixed on the branch, and both checks run again.

## The merge and the tag, on the owner's word

- [ ] The owner says merge: `git merge --no-ff release/<version>` into main, and push main to origin.
- [ ] An annotated tag on that merge commit, pushed to origin:

  ```
  git tag -a oocc-<version> -m "oocc <version>" <merge commit>
  git push origin oocc-<version>
  ```

  The tag is `oocc-<version>`, never `v<version>`, which would sit beside upstream cc65's `V2.x` tags.
- [ ] main stays at `<version>` until the next release commit sets the next one; there is no `-dev` suffix. The
      banner's `Git <sha>` tells builds apart.

## After the tag

- [ ] **oodos is told, through the owner:** the tag and its notes (the section on what oodos must change), for its
      pin move.
