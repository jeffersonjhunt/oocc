# Working on oocc

oocc is run from the oocs repository, as the other core repositories are: its rules across repositories are oocs's
`AGENTS.md`. The compiler's guide is [doc/guide/](doc/guide/README.md); the ABI is [spec/](spec/).

## Where work is tracked

- **Plans, designs, decisions and the backlog live in Gitea, not in this repository.** Each piece of work is an
  issue in the repository whose code it changes, on the OOCS project board, with its scope, who it's assigned to,
  what it waits on (its dependencies) and its milestone. A long design is a page in the oocs wiki, linked from its
  issue. The owner's decisions are recorded in the issue, quoted, with the date. Finished plans are listed in the
  wiki's archive index; git history keeps them.
- **This repository keeps what belongs with the code:** the code and its tests, the README and CHANGELOG, the
  guides and references, the specs and frozen interfaces, and this file.
- **A branch names its issue** (`feat/123-short-name`), and its pull request says `Closes #123`. `main` is
  protected: the owner merges pull requests, as merge commits, and is the only one who pushes to it.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`.
- **The plans that left the tree** (2026-12-13): the code's and the tests' comments still cite `plans/<stage>.md`,
  `BRIEF.md` and `doc/release/next.md` by path and section; they are on the GitHub mirror at
  [the last commit that had them](https://github.com/jeffersonjhunt/oocc/tree/ccc2137c86576a5116bb14e54b820685b8fbb47c).

## Testing: in proportion to the change

- **A branch, once, at its end:** `ci/check.sh changed`. While building, only the tests the change touches.
- No test that only records a size, a count or a time: a measurement is reported, not pinned.
