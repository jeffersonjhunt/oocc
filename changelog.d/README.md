# changelog.d

One file a change, named for its issue (`212.md`), holding the change's CHANGELOG.md entry as it will read under
the release's heading: a `- **What changed** (oocc#212): ...` bullet, wrapped at 120 columns as CHANGELOG.md is. A
change that closes several issues takes the first one's number. A second change on one issue adds a file of its own,
`N-WORD.md` (`212-docs.md`), never an edit to another's: two branches never write to the same file. CHANGELOG.md
gets its entries only from the release, and the gate fails a branch that adds an entry, a bullet, to it
(`ci/check-changelog.sh`).
The release runs `tools/changelog.sh VERSION YYYY-MM-DD`, which gathers these files into CHANGELOG.md under the
version's heading, by issue number (and on one number `N.md`, then `N-WORD.md` by WORD), and removes them
(doc/release/PROCEDURE.md). This README stays.
