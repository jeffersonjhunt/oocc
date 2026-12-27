# Working on oocc

oocc is run from the oocs repository, as the other core repositories are: its rules across repositories are oocs's
`AGENTS.md`. The compiler's guide is [doc/guide/](doc/guide/README.md); the ABI is [spec/](spec/).

## How work is run

- This repository follows the rules across the OOCS repositories in the oocs repository's `AGENTS.md`, and the
  **sdlc skill** (code-monkeys, 1.6.0 or later) with these settings:

  <!-- sdlc:begin -->
  tracker: gitea
  release.model: train
  roles.coordinator: claude-coord
  roles.builder: claude-builder
  skill.min_version: 1.6.0
  setup.roles: coordinated
  setup.hub: oocs
  setup.model: none
  setup.accepted: 2026-12-25
  <!-- sdlc:end -->

  `setup.hub: oocs`: what OOCS is, how its work reaches the owner and what it uses of the machine are in the
  oocs repository's `AGENTS.md`, and are not repeated here.

- **Work is tracked on the OOCS project board in Gitea:** each piece of work is an issue in the repository whose
  code it changes, a long design is a page in the oocs wiki, and the owner's decisions are quoted on the issue.
  `main` is protected: the owner merges pull requests.
- **This repository keeps what belongs with the code:** the code and its tests, the README and CHANGELOG, the
  guides and references, the specs and frozen interfaces, and this file.
- New issues use the templates in `.gitea/ISSUE_TEMPLATE/`.
- **A change's CHANGELOG entry is a fragment, `changelog.d/N.md`** (N its issue's number; a second change on one
  issue, `N-WORD.md`), never a line in CHANGELOG.md: two open branches then never conflict there, and the gate fails
  a branch that adds a line to CHANGELOG.md. The release gathers the fragments with `tools/changelog.sh`
  ([changelog.d/](changelog.d/README.md), oocc#237).
- **The plans that left the tree** (2026-12-13): the code's and the tests' comments still cite `plans/<stage>.md`,
  `BRIEF.md` and `doc/release/next.md` by path and section; they are on the GitHub mirror at
  [the last commit that had them](https://github.com/jeffersonjhunt/oocc/tree/ccc2137c86576a5116bb14e54b820685b8fbb47c).

## Testing: in proportion to the change

- **A branch, once, at its end, the gate:** `ci/check.sh changed`. While building, only the tests the change touches.
- **What the gate takes today:** 13 minutes, the median of its 14 recent passing runs in the gate logs on 2026-12-25
  (11 to 21, lock waits included). Reported, not pinned.
- No test that only records a size, a count or a time: a measurement is reported, not pinned.
