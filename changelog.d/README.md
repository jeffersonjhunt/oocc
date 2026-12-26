# changelog.d

One file a change, named for its issue (`212.md`), holding the change's CHANGELOG.md entry as it will read under
the release's heading: a `- **What changed** (oocc#212): ...` bullet, wrapped at 120 columns as CHANGELOG.md is. A
change that closes several issues takes the first one's number. CHANGELOG.md itself has no Unreleased section, and
the gate fails a branch that adds one (`ci/check-changelog.sh`): two branches never write to the same file. The
release runs `tools/changelog.sh VERSION [DATE]`, which gathers these files into CHANGELOG.md under the version's
heading, by issue number, and removes them (doc/release/PROCEDURE.md). This README stays.
