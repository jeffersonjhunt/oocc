# Working on oocc

oocc is run from the oocs repository, as the other core repositories are: its rules across repositories are oocs's
`AGENTS.md`. The compiler's guide is [doc/guide/](doc/guide/README.md); the ABI is [spec/](spec/).

## How work is run

- This repository follows the rules across the OOCS repositories in the oocs repository's `AGENTS.md`, and the
  **sdlc skill** (code-monkeys, 1.9.0 or later) with these settings:

  <!-- sdlc:begin -->
  tracker: gitea
  release.model: train
  roles.coordinator: claude-coord
  roles.builder: claude-builder
  skill.min_version: 1.9.0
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
  issue, `N-WORD.md`), never a bullet in CHANGELOG.md: two open branches then never conflict there, and the gate
  fails a branch that adds one. The release gathers the fragments with `tools/changelog.sh`
  ([changelog.d/](changelog.d/README.md), oocc#237).
- **The plans that left the tree** (2026-12-13): the code's and the tests' comments still cite `plans/<stage>.md`,
  `BRIEF.md` and `doc/release/next.md` by path and section; they are on the GitHub mirror at
  [the last commit that had them](https://github.com/jeffersonjhunt/oocc/tree/ccc2137c86576a5116bb14e54b820685b8fbb47c).

## Testing: in proportion to the change

- **A branch, once, at its end, the gate:** `sh ci/gate.sh`, which is `ci/check.sh changed` after the gate's own two
  checks (`test/gate`). While building, only the tests the change touches.
- **The gate of record is a run on the fleet's Actions runner** (oocc issue 256): `sh ci/gate.sh` on a fresh clone of
  the pushed commit, in this repository's own builder image ([tools/builder/](tools/builder/README.md): its
  Dockerfile is where a tool the gate needs goes), on a build host. With the sdlc skill's `forge.py`, after the push:

      forge.py gate start oocc --ref BRANCH --sha "$(git rev-parse HEAD)"    # prints the run
      forge.py gate wait oocc RUN --limit 1500     # 0 passed, 1 ended and did not pass, 4 still going: wait again

  Start it without `--cmd`: only the default command puts the mark `gate` on the commit, and that mark, with the
  run's page, is the record. A run can wait many minutes for the build host's lock before it starts.
  - **Every step runs there, the 32-bit check too.** A job has no Docker, so `ci/ilp32.sh` builds its 32-bit-long
    cc65 in the image, with the image's i686 compiler (`OOCC_ILP32_CC`), where a desk builds it in a linux/386
    container. No step is left out on the runner.
  - **The clone is one commit;** `ci/gate.sh` fetches main and the whole history from the job's own server and the
    sibling repositories from beside it, with no login, and fails if it cannot: it never runs fewer steps.
  - **The fallback, when the runner is out of reach:** `gate.sh --host any LOG sh ci/gate.sh` (the fleet's gate
    tool), or `sh ci/gate.sh` at a desk. A desk needs Docker for the 32-bit check, or `OOCC_ILP32_CC`.
  - **What stays off the runner, at a desk or on `gate.sh --host`:** the whole check on both architectures for a
    release or a commit offered to oodos as a pin (`ci/check.sh` with no mode, and `ci/remote.sh`: the build hosts
    are x86-64 alone); `ci/oodos-suites.sh`, the whole of OODOS's suites on a second machine; and anything timed
    (`util/bench`), which needs a quiet named host.
- **What the gate takes today:** 13 minutes, the median of its 14 recent passing runs in the gate logs on 2026-12-25
  (11 to 21, lock waits included). Reported, not pinned.
- No test that only records a size, a count or a time: a measurement is reported, not pinned.
