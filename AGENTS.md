# Working on oocc

oocc is run from the oocs repository, as the other core repositories are: its rules across repositories are oocs's
`AGENTS.md`. The compiler's guide is [doc/guide/](doc/guide/README.md); the ABI is [spec/](spec/).

## How work is run

- This repository follows the rules across the OOCS repositories in the oocs repository's `AGENTS.md`, and the
  **sdlc skill** (code-monkeys, 1.14.0 or later) with these settings:

  <!-- sdlc:begin -->
  tracker: gitea
  release.model: train
  roles.coordinator: claude-coord
  roles.builder: claude-builder
  skill.min_version: 1.14.0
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

- **A branch, once, at its end, the gate:** the steps `ci/check.sh changed` chooses. While building, only the tests
  the change touches.
- **The gate of record is a run on the fleet's Actions runner** (oocc issue 256): `ci/check.sh` with those steps
  named, on a fresh clone of the pushed commit, in this repository's own builder image
  ([tools/builder/](tools/builder/README.md): its Dockerfile is where a tool the gate needs goes), on a build host.
  **The job does not work out what changed; whoever starts the run names the steps** (the owner, 2026-12-28).
  At a desk, on the pushed commit, then with the sdlc skill's `forge.py`:

      ci/check.sh changed --list     # its `chosen:` line is the steps; it also runs nothing but says what would
      sh ci/check-changelog.sh origin/main     # the one check a job cannot run (below)
      forge.py gate start oocc --ref BRANCH --sha "$(git rev-parse HEAD)" --args "STEP..."    # prints the run
      forge.py gate wait oocc RUN --limit 1500     # 0 passed, 1 ended and did not pass, 4 still going: wait again

  `--args` is what follows `sh ci/check.sh` in the job: the names of the `chosen:` line, `none` when it chose none
  (the quick steps alone), and a name in one model as `NAME:MODEL` (`oo2:large` for `oo2@large`: the workflow takes
  no `@`); with no `--args`, everything runs. A name the map does not know fails the run. The
  mark `gate` on the commit, with the arguments in it, and the run's page are the record. An ordinary run holds
  the build host's gate lock shared, beside one other job (gate scaffold 4), and can wait for it before it starts.
  - **Not run in a job: the CHANGELOG check** (`ci/check-changelog.sh`), which compares with the merge base; a
    job's clone is one commit. It is a desk check, the second line above, and the run's output says it was not run.
  - **Every other step runs there, the 32-bit check too.** A job has no Docker, so `ci/ilp32.sh` builds its
    32-bit-long cc65 in the image, with the image's i686 compiler (`OOCC_ILP32_CC`), where a desk builds it in a
    linux/386 container.
  - **There is no fallback:** if the runner is out of reach, the owner is told.
  - **Both architectures are covered, and nothing is kept off the runner for another machine** (the owner,
    2026-12-30, oocc issue 286). x86-64 is the gate's: the build hosts are x86-64. arm64 is the desk's: the
    coordinator's and builders' machine is aarch64, where `ci/check.sh` runs OODOS's suites whole (the gate samples
    them on x86-64). At a release the coordinator also runs the whole check at the desk, beside the runner's gate
    of record.
  - **The benchmark ledger (`util/bench`) goes on the runner,** with `forge.py gate start oocc --ref BRANCH --sha SHA
    --cmd "COMMAND"`: it leaves no mark, and a baseline against a change is two runs. Its figures are emulated cycles
    and bytes, not wall time, so it needs no quiet host. **A run that measures wall time or the host's speed asks for
    one:** `--quiet-host` on the whole run, or `/gate/gate-quiet CMD` around the timed step
    ([tools/builder/README.md](tools/builder/README.md#a-quiet-host-for-a-timed-step)).
- **What the gate takes today:** 13 minutes, the median of its 14 recent passing runs in the gate logs on 2026-12-25
  (11 to 21, lock waits included). Reported, not pinned.
- No test that only records a size, a count or a time: a measurement is reported, not pinned.
