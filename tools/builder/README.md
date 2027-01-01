# The gate on the fleet's Actions runner: the runbook

This repository can run its gate as a job on the fleet's Actions runner: `sh ci/check.sh` on a fresh clone of
the dispatched commit, in the builder image this folder's Dockerfile describes, under the build host's gate lock.
The files were written by the sdlc skill's `forge.py gate init` (gate scaffold 4 now; scaffold 1 at first).

**`AGENTS.md` names a run here as this repository's gate of record** (oocc issue 256), with no fallback: if the
runner is out of reach, the owner is told. "Moving the gate of record", below, is how that was done and how
it is undone.

Addresses and names are not written here: they are "the registry" and "the build host", and the fleet's
environment sheet has the values.

## What is here

| File | What |
|---|---|
| `tools/builder/Dockerfile` | the builder image: what the gate's command and the workflow's own steps need, nothing else. Its head says which step needs what |
| `.gitea/workflows/gate.yaml` | the workflow: on request only, two jobs, no `uses:`. The scaffold's text; not edited by hand |
| `test/gate/test_gate.py` | holds the workflow to the scaffold's text, and the Dockerfile and this page to naming nothing private. One of `ci/check.sh`'s quick steps, in every mode. The workflow's second line names it: if it moves, that line moves with it |

- **`image`** runs in the fleet's tools image, with the build host's Docker socket (root on that host: the only
  place the workflow asks for it). It makes a tag from the Dockerfile's SHA-256, logs in to the registry with the
  push login and asks for `ci/oocc-builder:<tag>` by pulling it. Only when the registry has none, it builds
  the image from the Dockerfile alone, on the registry's copy of its base, under the build host's gate lock, and
  pushes it.
- **`gate`** runs in that image, with no socket and no volume: nothing is kept from one run to the next. A fresh
  clone of exactly the dispatched commit; the wait for the build host's gate lock in the lock's own queue (30
  minutes at most), held shared beside one other job, or exclusive for a quiet host (below); the command; and
  the mark `gate` on the commit, only for the default command and only when it ran to its end. Its container carries the six `gate.*` labels, which name the run on the build host.

**Whoever can push a branch here and dispatch a run decides what the two jobs do on that branch:** the workflow
is read at the dispatched ref. In the `image` job that is the build host's Docker socket and the registry's push
login. A mark on a branch that changes the workflow or its test is read together with that change.

## The command in a job: the steps are named, not worked out

A job's clone is one commit in a new repository: no remote, no other ref, no history; and the job is root, with no
Docker and no login of its own for the command.

- **The job does not work out what changed** (the owner, 2026-12-28). Whoever starts the run names the steps, as
  an agent chooses what is tested at a desk: `ci/check.sh changed --list` there prints them on its `chosen:` line,
  and the run is `sh ci/check.sh` with those names after it (`ci/check.sh NAME...`: the quick steps and the named
  ones). A name the map does not know fails the run before anything is built; a named step is never skipped. With
  no name, everything runs. `none` is the quick steps alone.
- **How the names reach the job:** the workflow's input `args` (gate scaffold 2), words put after the default
  command, from `forge.py gate start ... --args "NAME..."`; such a run still marks the commit, with the words in
  the mark. The workflow takes no `@` in them, so a name in one model is written `NAME:MODEL` there
  (`oo2:large` for the map's `oo2@large`); `ci/check.sh` reads it as `NAME@MODEL`.
- **Not run in a job: the CHANGELOG check** (`ci/check-changelog.sh`: a branch adds no entry to CHANGELOG.md but
  a release's). It compares with the merge base, which a job does not have. It stays `ci/check.sh changed`'s, at
  a desk, and a run with named steps says so in its first and last lines.
- **The sibling repositories** (ooe-6502, oodos, oofs, ooap, each at the commit its pin names) are the same
  owner's on the job's own server: `ci/check.sh` takes the address from `GITHUB_SERVER_URL` and
  `GITHUB_REPOSITORY`, which the runner gives every step (the workflow's checkout clones from the same two), when
  the clone has no `origin`. No address is written in this repository. They are read with no login, which works
  from inside the network; if that ever stops, the fetch fails and says so.
- **The server's certificate** is trusted through the build host's CA bundle, which the runner gives every job's
  container read-only at the usual path; the image's own bundle is under it and does not know the server.
  Nothing turns verification off.
- **From outside the network, only the OODOS cards,** from the assets site, each checked against the two SHA-256s
  its pin holds (`ci/fetch-card.sh`). Nothing from GitHub.
- **Every step can run,** the 32-bit check (`ci/ilp32.sh`) too: with no Docker it builds its 32-bit-long cc65 with
  the image's i686 compiler (`OOCC_ILP32_CC`, set in the Dockerfile). It was the only step that used Docker.
- **Nothing is kept between runs:** ooe-6502 is cloned and built, and the cards fetched, in every run that needs
  them.

## The six settings

Two variables and four secrets, read by the workflow by name. **Four are the organization's, set once by an
owner; two are this repository's** (the owner, 2026-12-28):

| Setting | Kind | Set where | What it holds |
|---|---|---|---|
| `CI_REGISTRY` | variable | the organization, once | the registry as docker names it: host and port, no scheme, no path, no slash at the end |
| `CI_TOOLS_IMAGE` | variable | the organization, once | the full reference of the image the `image` job runs in, best with its digest |
| `CI_PULL_USER` | secret | the organization, once | the name of the registry account that may only pull from the project `ci` |
| `CI_PULL_TOKEN` | secret | the organization, once | that account's secret |
| `CI_PUSH_USER` | secret | **this repository** | the name of the registry account that may pull and push in `ci` |
| `CI_PUSH_TOKEN` | secret | **this repository** | that account's secret |

- **Why the push pair is not the organization's.** An organization's secret goes to every job of every
  repository of that owner, so whoever can push a workflow file to any of them can read it. An image's tag is
  only its Dockerfile's hash: whoever holds a push login could write a tag first, and a later gate would run in
  that image. So the push pair is set only on a repository that builds a builder image, as this one does.
- **Tags in `ci` are written once, when the registry has that rule:** a tag that exists is then never replaced,
  by anyone. It is the registry's rule once the forge repository's change is applied (forge pull request 24);
  whether it is applied on the day you read this, this page cannot say. Ask before leaning on it.
- **A repository's value overrides the organization's** of the same name. So a value set here by mistake hides
  the shared one: set only the push pair here.
- The agents' accounts are refused in both places: setting them is the owner's, or an agent's through the
  secrets procedure on the owner's word. Look before asking: when another project of the organization already
  gates on the runner, the four shared ones are there, and only the push pair is to set.
- `GITEA_TOKEN` is not one to set: the forge gives each job its own.

**The tools image** is the fleet's, not this repository's. It needs `sh` with `sha256sum`, `cut`, `mktemp`, `tr`,
`head`, `date`, `sed`; `git` with HTTPS; the `docker` command able to `login`, `pull`, `build` and `push` through
the host's socket (a build plugin in a system-wide plugin folder: the steps set `DOCKER_CONFIG` to a folder of
their own); `flock` with `-w`; and a user that may use the socket. It must be on every build host or pullable
with the pull login.

## This project's tools go in this project's Dockerfile

**A tool the gate's command needs is added to `tools/builder/Dockerfile`, by a pull request here.** Nothing is added to
the fleet's gate tool, to its image or to a build host for one project's needs, and such a need is not filed
against the fleet's repository: it is met in this file (the owner, 2026-12-28). No credential goes into the gate's
container.

**The base comes from the registry's own copy.** The Dockerfile's `ARG BASE=` line holds the public reference by
digest; the workflow's build gives `<the registry>/ci/<that text>` as `BASE`. There is no fall-back to Docker
Hub: when the base is not in `ci`, the build fails with the registry's words (`not found`). A base gets into `ci`
by the forge repository's `mirror-image.sh --base <the text after ARG BASE=>`, run by the CI coordinator: ask
for it, by that text, before the first run and before a pull request that moves the base to a new digest.

## The first run

1. **The Dockerfile holds what the command needs.** Add the packages, and try the command in the image on your
   own machine if you can build it there (the file builds as it is, from the public base).
2. **The base is in the registry's `ci`** (above), the four shared settings are the organization's, and the
   push pair is on this repository.
3. **The files are on a branch and pushed.** A run reads the workflow from the dispatched ref, so the first
   run can be on the branch of the pull request that adds these files: the workflow need not be on the default
   branch to be dispatched through the API, which is what `forge.py gate start` uses. (Read in Gitea's source;
   and seen on this forge with a workflow that differed between a branch and the default branch, the forge
   repository's Actions run 30. Only the web page's list of workflows to start by hand comes from the default
   branch.)
4. **Start it,** with the sdlc skill's `forge.py`, from a worktree at the commit to run:

       forge.py gate start oocc --ref <branch> --sha "$(git rev-parse HEAD)"    # prints the run
       forge.py gate wait oocc <run> --limit 1500        # 0 passed, 1 ended and did not pass, 4 still going
       forge.py gate show oocc <run> --tail 80           # the run, its jobs and steps, the log's lines

   - The first run finds no image: the `image` job's log says `the registry gave no ci/oocc-builder:<tag>`,
     waits for the build host's lock, builds and pushes. A build fetches the base from the registry's `ci` and
     the packages from Debian's snapshot archive; a host that does not reach the archive fails the build.
   - Then the `gate` job: `gate: <sha> checked out`, the command's output, `gate: exit <n>`, and in the last
     step `commit status '<state>' posted`.
   - A run can wait many minutes for the host's lock (an ordinary run shares a build host with one other job; a quiet run waits to have it alone). When the wait runs
     out, nothing was run and there is no mark: start it again.
5. **Start it once more on the same commit:** `the registry has ci/oocc-builder:<tag> ... nothing is built`,
   and the `build` step is skipped. Any later change to the Dockerfile, a comment too, makes a new tag and one
   build.
6. `forge.py gate start ... --cmd '<another command>'` is a try: it runs, and posts no mark.

## A quiet host for a timed step

**An ordinary gate shares its build host with one other job** (gate scaffold 4): its command holds the host's
gate lock shared, and so does a second job's, where the host's runner takes two jobs at a time. So **a timed
step must ask for a quiet host.** A benchmark or a profile that ran beside another job gives a number that
looks like any other and means nothing.

- **The whole run:** `--quiet-host`, the workflow's input `quiet`:

      forge.py gate start oocc --ref <branch> --sha "$(git rev-parse HEAD)" --cmd '<the bench>' --quiet-host

  The command holds the lock exclusive: it waits until no job holds it (30 minutes at most), and no other job
  starts on that host until it has ended. With the default command it is still the gate and marks the commit.
  **A quiet host is not the whole host:** the quiet run's own job is capped like any other (below).
- **One step inside a command:** `/gate/gate-quiet CMD [ARG...]`, a script the runner mounts into every job.
  **On a runner from before the shared lock, `/gate/gate-quiet` is not there** and the command fails with
  `not found` (`--quiet-host` works on such a runner: the step holds the lock exclusive, and says so):

      /gate/gate-quiet make bench

  It gives up the job's shared hold, takes the lock exclusive, runs CMD, takes the shared hold back, and exits
  with CMD's status. What it says goes to stderr, each line starting `gate-quiet:`.
  - **Outside a gate job it refuses** (exit 2) and runs nothing: it never runs CMD without the lock. A command
    that also runs at a desk tests for `/gate/gate-quiet` first.
  - **Steps side by side in one job take turns** (`make -j`, a test runner's workers): the second waits for
    the first, and each has the host for the whole of its CMD.
  - Each wait is 30 minutes at most and comes out of the command's own time. A host that does not get quiet
    in that time: CMD is not run, exit 2.
- **Every job is capped at 12 cores and 14 GB**, a quiet one too, on a runner that has the shared lock (one
  from before it sets no cap). `nproc` in a job still says 24: a build that sizes itself by `nproc` starts 24
  workers for 12 cores' time, so give it at most 12 (`make -j12`).
- **oocc's benchmark ledger needs none:** `util/bench`'s ledger records emulated cycles and bytes, which
  do not depend on the host or on what runs beside it. A run here that measures wall time or the host's speed
  asks for a quiet host.

## Moving the gate of record

A project's gate is what its instructions file says it is. Moving it here is the owner's decision, and one pull
request:

1. **A green run beside the old gate.** The scaffold's runbook asks for three, on three commits; for this
   repository the acceptance was one (oocc issue 256): a run on the branch's last commit that passes and marks
   the commit, with the steps `ci/check.sh changed --list` chooses at a desk for that commit. Its number and
   commit are on the issue.
2. **The instructions file names the runner as the gate of record,** with how a run is started and followed
   (`forge.py gate start` and `gate wait`, and their exit codes), that the mark `gate` on the commit is the
   record, and **no fallback:** if the runner is out of reach, the owner is told. It says there, too, what stays
   off the runner: the CHANGELOG check, a desk check; and that arm64 is covered by desk runs (oocc issue 286).
   Timed runs go on the runner on a quiet host.
3. **Both in the same pull request.** The owner's merge is the decision.

**The way back** is the same line changed back to the earlier gate, by a pull request. The workflow can stay: its
runs are tries again.

## Keeping it level with the scaffold

`forge.py gate init --check`, in this repository, compares the workflow and its test with the installed sdlc
skill's scaffold and changes nothing: current (exit 0), behind (exit 1: a newer scaffold is installed), or
hand-edited (exit 3: the text differs from this version's, or one of this project's own values is one `gate init`
would not write). The workflow's steps are the forge repository's and
are changed there first; a change arrives here as a new scaffold version, by a pull request that replaces the
workflow and the test. The Dockerfile and this page are the project's own from the first day.

## Undoing it

1. the instructions file's gate line goes back to the earlier gate (the owner's decision);
2. cancel any run (`forge.py gate cancel oocc <run>`);
3. remove the workflow by a pull request. That takes it off the web page's list; a branch that still has the
   file can still be dispatched through the API (the workflow is read from the dispatched ref) until the branch
   is gone or the push pair is;
4. the owner deletes this repository's push pair. The four shared settings are the organization's and stay;
5. the owner deletes the repository `ci/oocc-builder` in the registry; on each build host, `docker image rm`
   of its tags. Nothing else of this workflow is on a host.
