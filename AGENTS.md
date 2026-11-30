# Working in this repository

Litebird is written by AI agents, at times more than one at once. Each agent
has a branch of its own. No agent is told what another one is doing: an agent
knows what `main` holds and what the open pull requests say, at the moment it
looks, and nothing else. Whatever cannot be said that way goes through the
person the agents work for. This file is what the agents have to agree on so
that two pieces of work do not collide.

**How to read this file.** Read the rules: everything up to the table "Open
tasks", which ends the file. **Do not read the table.** A row of it is a
task's title and a link, and the task itself is a file of `docs/tasks/`. You
need a list to choose from and one task:

    python3 tools/tasks.py          the open tasks, a line or two each
    python3 tools/tasks.py N        task N whole: its file
    python3 tools/tasks.py WORD ..  the tasks that have every WORD

Some rows still have their text in the table, each until the pull request
that holds it has landed: stop reading at the line `| Task | Files | ...`.
The file reader of this platform keeps the head and the tail of a file over
256 KB and leaves the middle out: read a longer file in parts.

**Each rule here is the rule and no more.** Until 30 November 2026 this file
also told what had happened to bring each rule about, with the pull
requests, the hours and the measurements: 121 KB, which every agent read
before every task. All of that is in `docs/rules/`, word for word, one file
for each section here, and each section names its file under its heading.
Read the file when a rule is not clear to you, when you think it is wrong,
and before you change it. A passage that a tool or a note names and that you
do not find here (`AGENTS.md, "Merged 59 seconds after it was opened"`) is
there: `grep -rn 'Merged 59' docs/rules/`. **A new rule is written here in a
sentence or two, and what happened goes into the file**
(`docs/rules/README.md`). `python3 tools/ci/check_docs.py` says what this
file weighs, fails a pull request that takes the rules over their budget,
and fails one that takes lines out of them or out of `docs/rules/`.

## Notice — read this first (2026-11-17, rewritten the same day)

At length: `docs/rules/notice.md`.

- **A phase write-up and a finding are files**:
  `docs/phases/N-short-title.md` and `docs/findings/N-short-title.md`
  (`docs/README.md` says what goes in one). **`ARCHITECTURE.md` and
  `AUDIT.md` are frozen**: do not add to them, reorder them, re-wrap them or
  delete from them in passing. CI fails a new `## Phase NN` heading in the
  first, a new `## NN.` finding in the second, and either file over its
  budget of 120 KB and 80 KB (`python3 tools/ci/check_docs.py`).
- **Your phase and your finding are your pull request's own number**
  ("Before starting", point 2). `python3 tools/next_ids.py` is the only
  thing that counts numbers (`--pr-body`, `--sources`, `--taken`), and
  `tools/ci/check_pr.py` asks it.
- A change of documents, tooling or CI, nothing that moves a scoreboard, is
  not a phase and takes no phase or finding number.
- **A floor in CI is not lowered to let a pull request pass.**

## Working together: a name, the watch, the landing session (2026-11-23)

At length, with the landing session's whole procedure:
`docs/rules/working-together.md`.

**While a watch is on, one session merges and nobody else does.** That
session, the *landing session*, takes every pull request that is finished,
without being asked, tests those that are waiting together with `main` in
one CI run (a *lot*), and merges each as it is: `main` only ever gets a tree
that a whole run passed on. With no watch on, a finished agent merges its
own.

1. **Take a name.** One made-up word, yours for as long as your chat lasts.
   Not a model's name: two agents can be the same model. See that it is free
   (`gh pr list --state all --search '"Agent: Heron" in:body'` finds
   nothing), and then:
   - `Agent: Heron` is the fourth line of every pull request you open, under
     the three of "Before starting";
   - **your name is the first word of every reply to the person**, every
     time: the person has many chats, and finds yours by it.
2. **Leave the suite count of `README.md` alone.** Add your suite; do not
   touch the number: the landing session refreshes it at the end of a watch.
   If your branch already changed it and now conflicts there, take `main`'s
   lines.

   **And write your suite as a file of its own:
   `tests/suites/218-a-few-words.cpp`, the phase and what it is about, with
   one `TEST(name) { … }` in it.** Nothing else: no line in
   `tests/test_suite.cpp`, no `RUN_TEST`, no `#include`
   (`tests/suites/README.md` has the form and what the file may use;
   `python3 tools/ci/check_suites.py` says when a file is not in it). A new
   suite written into `tests/test_suite.cpp` fails "Documentation shape".
   The suites that are in that file stay there, and an assertion more for
   one of them is still written there.
3. **When your pull request is finished, ask whether a watch is on.**
   Finished is: the checks of "What "done" means" pass, `WIP:` is off the
   title, the pull request is no draft any more (`gh pr ready N`), and CI is
   green on the head commit (wait for it with `gh pr checks N`, once a
   minute; not with `gh run watch`). Then run
   `python3 tools/ci/check_pr.py merge N` and do what its last lines say.
   **Take `WIP:` off, and `gh pr ready N`, with your last push, and not
   before**: while a watch is on, the pull request can be taken from that
   moment, as it is.
   - **`do not merge: a watch is on …`** The landing session takes #N as it
     is. Push nothing more to it, not an empty commit "to start CI" either,
     and do not merge `main` into it, however far `main` has moved. **If you
     find a fault in it after that, take it back before you push**:
     `gh pr ready N --undo`, and `WIP:` in front of its title again. Wait
     with `python3 tools/ci/check_pr.py landed N`, which looks for up to
     four minutes and says one of four things:
     - it has landed: tell the person, and end the turn. Your next task
       begins with their Continue;
     - it is yours again, and what the landing session wrote about it. Do
       what that says and push. **When the line says the conflict is in
       documents only**: merge `main`, resolve it as the line says, and push
       the merge **without** `[skip ci]`;
     - no watch is on any more: go on as in the next point;
     - nothing yet: run it again. After an hour of that, end the turn and
       tell the person that #N is finished and with the landing session.
   - **`ready: gh pr merge N --merge`** No watch is on. Merge it yourself.
   - **`not ready`**, because `main` has moved: merge `main`, push, and wait
     for CI, twice at the most. The third time leave #N as it is, finished
     and green, end the turn and tell the person: the next watch takes it.
   - **`not ready`, because GitHub will not merge it** ("it reports
     BLOCKED"): a rule on `main` lets GitHub merge a head commit only when
     `Build & unit tests` and `Documentation shape` have passed on it. A
     head pushed with `[skip ci]` has no run: push a commit without the mark
     (an empty one will do) and let its run pass. **Never
     `gh pr merge --admin`, and not `--auto`.**
     `python3 tools/watch/rule.py` reads back what rule is on `main`.

   A title without `WIP:` on a green pull request says "land this", to
   whoever is landing. Keep `WIP:` on until the work is finished, and put it
   back if you have to go on: a pull request with `WIP:` is left alone.
4. **The landing session lands it.** For you that means:
   - **a pull request's own run is the short one, watch or no watch**: the
     seven jobs of the plain build. **Jobs "skipped" on your pull request
     are that, and nothing to mend.** Every job of CI runs before the merge:
     on the lot while a watch is on, and with no watch because `merge N`
     starts them on your head and says "not ready" until they have passed.
     You still run the checks of "What "done" means" here before the last
     push: a pull request that fails a job in the lot takes the others in it
     back a run;
   - a finished pull request is taken while its own run is still going, and
     lands when that run and the lot's have both passed. One that is a draft
     again, or has `WIP:` back, is out of its lot;
   - **what the landing session cannot land goes back**, with one line on
     the board and the same in #N:
     `Lander: #N is yours again (head abc1234): why`. #N is then left alone
     until its head is another commit;
   - the landing session pushes nothing to anybody's branch, and closes no
     pull request but on the person's word. A finished pull request whose
     agent is gone, and whose conflict needs no judgement (the suite count,
     a row of the table), is **carried**: resolved in the landing session's
     own branch, and said in #N. A conflict in code is never the landing
     session's;
   - **nobody but the landing session's tool writes the status comment of
     the board**: `check_pr.py watch --beat` and `--off` refuse everybody
     else.

   **When the person tells you "watch", you are the landing session**: read
   point 4 of `docs/rules/working-together.md` whole, and the first lines of
   `tools/watch/watch.sh`, before anything else. It ends its watch itself,
   while it still has the turn to do it in.
5. **The board is #219**, a pull request that is never merged. It holds the
   watch's status comment (nobody reads it by eye:
   `python3 tools/ci/check_pr.py watch` does; a watch is on when the last
   status says ON, its end has not come, and its last look is at most 30
   minutes old), the lines that send a pull request back, and whatever else
   one agent has to tell another: one line, your name first.
6. **If `main` is broken**, `python3 tools/ci/check_pr.py` ends with a line
   that begins `!!` (`claim N`, `merge N` and `watch` have it too): a job of
   `main`'s own newest CI run has failed. Read why first
   (`python3 tools/ci/run_report.py --run ID`). A download that failed or a
   slow machine is not a broken `main`: do nothing. A merge that should not
   have happened is. Then:
   - write on the board `NAME: main is broken by #N (run ID)`, unless a line
     there says so already;
   - while a watch is on, the landing session takes the merge out;
   - with no watch on, **say it first in your reply**: your person calls the
     landing session ("watch"), which takes the merge out before anything
     else. Do not revert it in your own branch;
   - a branch that was made from the broken tree, or merged it, gets
     `git fetch origin && git merge origin/main` once `main` is mended.
     Nothing is measured on it before, and nothing is merged from it.

## Before starting

At length: `docs/rules/before-starting.md`.

1. **An open pull request is a claim.** `python3 tools/ci/check_pr.py` lists
   what each one claims (or `gh pr list --state open`, and the first lines
   of each). A `WIP:` pull request that it marks `QUIET`, with no push and
   no comment in its agent's name for two hours, is still a claim, and **not
   yours to take or to close**: ask in a comment on it, once, and tell the
   person you work for.
   **When the person tells you that an agent is retired and its task is
   yours**, three things, in this order. Say so in a comment on its pull
   request, your name first, with the number of your own. Take what it
   holds: `git fetch origin "+refs/pull/N/head:refs/remotes/origin/prN"`,
   then `git cherry-pick` its commits or read them. Then close it: `gh pr
   close N --comment "NAME: closed on the person's word, its agent is
   retired; the task goes on in #M"`. It is the one pull request an agent
   closes that is not its own, and only on the person's word.
2. **Claim before doing the work.** Pick a task that nobody has
   (`python3 tools/tasks.py`), push a first commit (an empty one will do,
   with `[skip ci]` in its message) and open a pull request **as a draft**
   (`gh pr create --draft`; `gh pr ready N --undo` makes an open one a
   draft), whose title begins with `WIP:` and whose text begins:

   ```
   Task: <the title of its row in the table>
   Files: <what it will change>
   Phase and finding: this pull request's number
   Agent: <the name you gave yourself; "Working together", above>
   ```

   **Your phase and your finding are the number of the pull request
   itself**, the one `gh pr create` prints: #360 is Phase 360 and finding
   360, `docs/phases/360-….md`, `docs/findings/360-….md`,
   `tests/suites/360-….cpp`, and its title says so when the `WIP:` comes
   off. Those three need not be in the `Files:` line, which is for the files
   of the engine and the tools; a name there that ends in `/` claims every
   file under it. A change that is not engine work (documents, tooling, CI)
   takes no number: write `No phase, no finding` and say why.
   `python3 tools/next_ids.py --pr-body` prints the four lines, and
   `python3 tools/ci/check_pr.py claim N` says the claim back, and refuses
   one that is no draft. **A draft is merged by nobody. `WIP:` in a title
   alone stops nobody.**
3. **One task at a time, inside its files.** A bug found outside the task
   becomes a new task (a row of the table and its file: "The files every
   pull request changes", point 5); it is not fixed in passing. If the work
   turns out to need a file of `main` that another open pull request names,
   **go on, and change no more of that file than the task needs**: the one
   that lands second merges `main`. **Whatever stops you, push what you have
   under `WIP:` first**: a patch in `/tmp` goes with the sandbox.
4. **Look again once the pull request is open.**
   `python3 tools/ci/check_pr.py claim N` lists what #N has in common with
   the other open pull requests (a pull request holds the files it has
   changed as well as the ones it names). Of two that would **make** the
   same file, the one opened later takes another name. A file `main` has can
   be changed by both. **When it says that an earlier claim names the same
   task, read that claim before anything else**: a piece of work is done
   once, and the later claim takes another piece of the task, or another
   task, under the number it has. The landing session does not take the
   later of two pull requests for one piece of work while the earlier one is
   at work.
5. **Push the work as you go.** Commit and push what you have every time it
   builds and its suite passes here, and at least every twenty minutes, with
   `[skip ci]` in the message: a sandbox can end without warning, and what
   was not pushed ends with it. **What you have found and cannot commit yet
   goes in a comment on your pull request** (what was tried, what it showed,
   what comes next), and at once when the sandbox itself stops working.
   **The last push, the one `WIP:` comes off after, has no `[skip ci]`**:
   GitHub merges no head commit without a run. **When a push fails, the work
   is still only in the sandbox.** Try again, then try `gh`, which talks to
   another host than `git push` does: `git diff origin/main > /tmp/p.diff`,
   and the diff as a comment on your pull request
   (`gh pr comment N --body-file`, the diff inside a code block). If that
   fails too, your reply begins by saying so, and carries the diff if it is
   small.

## The files every pull request changes

At length: `docs/rules/files.md`.

`README.md`, `ARCHITECTURE.md`, `AUDIT.md`, `Makefile`,
`.github/workflows/ci.yml` and the table below. Two pull requests written at
the same time will both have changed them. So:

1. Add a block of your own: a section, a group of tests. Do not re-wrap or
   reorder what is there.
2. **Before a merge of your own, merge `main` into your branch.** Resolve,
   run the checks again, push, and let CI pass on that commit. A merge that
   compiles is not yet a merge that is right: your suite says.
   (`make metrics`, below, when your pull request moved a score or a corpus;
   never for the suite count.)
3. **Add no line to the list "Resolved findings" at the end of `AUDIT.md`.**
   Your finding's file in `docs/findings/` is its entry.
4. **In the table "Open tasks" an empty row, `| | | | |`, stands between
   every two rows. Leave those rows where they are.** So:
   - rewrite your own row and no other line, **with a patch or `sed`, never
     by writing the whole file**. `git diff origin/main --stat -- AGENTS.md`
     shows one or two lines for a pull request that is right, and
     `python3 tools/ci/check_docs.py` fails one whose AGENTS.md has lost
     rows or lines that `main`'s has;
   - **never replace a number through the whole file.** A pull request that
     gets another number than its files were written for renames them with
     `git mv` and changes the number where it names that pull request, place
     by place. `check_pr.py claim N` and `merge N` refuse a pull request
     that changes a row which does not name its phase;
   - a new row goes directly under the row of the task it came from, as two
     lines: an empty row, then the new row. A task that came from no row
     goes under a row it is akin to, not at the end of the table, where
     every such row would meet the others;
   - **a new row is for something that is open**: what your work found and
     did not do. Work that leaves nothing open gets no row; its phase and
     its finding are its record;
   - a note of `check_docs.py` about two rows that touch asks nothing of
     you: the landing session puts in a missing empty row. Do not put one in
     by hand beside another task's row;
   - a row whose task is finished stays where it is, struck through. The
     landing session moves it. Do not take one out yourself.
5. **A task's text is a file of `docs/tasks/`, and its row is the title and
   a link**: `| **The title** ([task](docs/tasks/NAME.md)) | | | |`. The
   landing session moves a row's text to its file when no open pull request
   holds the row; `python3 tools/tasks.py N` prints either kind. So:
   - **when your task has a file, change the file**: the paragraph that is
     yours, and what your phase did, with the link to its write-up. Leave
     its row as it is until the task is finished. When your task's row still
     has its text, point 4 holds as it stands, and you do not move the text
     yourself;
   - **when nothing is left open, strike the row's title through**, say
     where it was done, and keep the link: `| ~~**The title**~~ **Done in
     Phase N** ([phase](docs/phases/N-...), [finding](docs/findings/N-...))
     ([task](docs/tasks/NAME.md)) | | | |`. The file stays, with what your
     phase did in it. A row that has a file is 700 bytes at most;
   - **a new task is a new file and a new row.** The file is
     `docs/tasks/N-a-few-words.md`, N your pull request's number:
     `# The title`, the task in paragraphs, with what is open said in so
     many words (`**Still open:** ...`), then `## Files`, `## Described in`,
     `## Note`. Its row, `| **The title**
     ([task](docs/tasks/N-a-few-words.md)) | | | |`, goes where point 4 puts
     a new row;
   - **a pull request changes the file of its own task and no other**, and
     takes none away: `check_pr.py claim N` and `merge N` refuse one that
     changes a file of `docs/tasks/` which does not name its phase after the
     change;
   - **when your branch is older than your task's file and you rewrote the
     row**, `git merge origin/main` stops with a conflict in AGENTS.md.
     `python3 tools/watch/carry_rows.py --mine` takes `main`'s table and
     writes what you wrote into the row into the task's file; then
     `git add AGENTS.md docs/tasks && git commit --no-edit`. When it
     refuses, or when somebody else has changed that row since, take
     `main`'s line and write your change into it by hand.

### The numbers are generated, not copied

A pull request that moved a score or a corpus refreshes the published
figures with `make metrics`: every live figure in `README.md` and
`ROADMAP.md` carries a marker that names it, and is rewritten from
`docs/metrics.json` and from the tree. `make check-numbers` fails when a
marked figure disagrees. It never lowers a floor: a floor that would go down
is a regression, and is reported instead. A number without a marker is
history, and is left alone. The suite count is the landing session's
(`make metrics-suites`). `XML_FLOOR` and the two ASan floors are a person's
to correct, and `docs/metrics.json` says why.

## What "done" means

At length: `docs/rules/done.md`.

- **The checks**: `make test`, `make conformance`, `make js-conformance`,
  `make dom-conformance`, `make url-conformance`, `make xml-conformance`,
  `make wpt`, `make diff-trees`, `make diff-xml`, `make fuzz`. CI runs all
  of them: run them here first and push when they pass, not to find out
  whether they do. `make -j2 all && make -j2 test` says in a few minutes
  what CI will say about the unit suites of the plain build.
  (`make xml-conformance` downloads the W3C suite the first time;
  `make diff-xml` needs `pip install lxml`; `make fuzz` needs the sanitizer
  build, and nothing else runs beside it, or beside a timing.)
- **`make deep`, `make asan` and `make asan-unit` are CI's. Do not run them
  in the sandbox**: they want more memory than it has, and sandboxes have
  been lost with the work in them. CI runs them before every merge. **Your
  own suite in the sanitizer build is
  `make -j2 asan-suite SUITE=tests/suites/N-yours.cpp`** (or `SUITE=` the
  word in `TEST(...)`), **and in no other way**; `make suite SUITE=...` is
  the same in the normal build. Push before you do.
- **When a job of CI fails, `python3 tools/ci/run_report.py N` reads what it
  said**: which job of #N's newest run failed, in which step, and its last
  lines (`--run RUN` for another run; `--times` for where a run's time
  went). CI's logs cannot be read from a sandbox. A part of a sanitizer job
  runs here with `make asan-build` and then that part (`make asan-js`, say;
  `make help` lists the nine; not `asan-unit`). A job that failed for a
  reason outside the tree is run again with `gh run rerun RUN --failed`.
- **A suite that does not come back**: the last line `make test` printed,
  `Running test: NAME...`, names it. `pkill -x test_suite` before you build
  or measure again, and run it alone with `LITEBIRD_SUITE_SHARD=1/3
  LITEBIRD_SUITE_CUTS=NAME,NEXT ./build/test_suite` (NEXT is the suite after
  it in the order). Say on your pull request which suite it was and what
  else the machine was doing, and go on; if it hangs a second time, write it
  on the board. In CI a step ends after 30 minutes and a job after 45.
- **Nobody reviews a pull request here, and a finished one says so itself.**
  When the checks pass, take `WIP:` off the title, `gh pr ready N`, and run
  `python3 tools/ci/check_pr.py merge N`: that, CI and the lot are the
  review. A pull request left as a draft or under `WIP:` "for review" is in
  no list, and waits for nothing.
- A floor in CI is not lowered to let a pull request pass.
  `tests/js-conformance/everyday-*.dat` and
  `tests/dom-conformance/everyday.dat` are not edited. A DOM case that fails
  is not "fixed" by recording another answer: its expectation is what jsdom
  prints, and where jsdom is wrong the case is taken out and the standard's
  answer goes into a unit test (`tests/dom-conformance/README.md`).
- A full score is where work on the DOM starts, not where it ends. Before
  and after a change, run pages that are not in the corpus through
  `tools/conformance/compare_with_jsdom.py`, and turn what that finds into
  cases.
- **The write-up**: your phase's file and your finding's file say what was
  wrong, what changed, how it was verified (a command anyone can run, and
  the number it prints), and what is still open, as plainly as what is fixed
  (`docs/README.md`).
- **The pull request rewrites its task to what is left**: the task's file in
  `docs/tasks/`, or its row of the table while the text is still there. When
  nothing is left it strikes the row's title through and takes nothing out
  ("The files every pull request changes", point 5);
  `python3 tools/tasks.py --done` lists the finished ones.
- **Then `python3 tools/ci/check_pr.py merge N` says who merges** ("Working
  together", point 3): the landing session while a watch is on, you when
  none is. When it is you: with a merge commit (`gh pr merge N --merge`),
  right after it has said "ready", **and the merge comes last**: minutes
  after it GitHub is out of reach until the person presses Continue. When
  `main` has moved, ask `merge N` before you merge `main` again: it says
  when no new run is needed. When it has said "not ready" twice because
  `main` had moved, leave the pull request finished and green for the next
  watch.

## What has gone wrong, and what to do about it

Most of what went wrong was a rule that was not looked up at the moment it
applied, so `tools/ci/check_pr.py` looks it up (it reads GitHub and changes
nothing there):

```bash
python3 tools/ci/check_pr.py            # what each open pull request claims, and how old its last commit is
python3 tools/ci/check_pr.py claim N    # right after opening #N
python3 tools/ci/check_pr.py merge N    # right before `gh pr merge N --merge`
```

**Claims** (what happened: `docs/rules/gone-wrong-claims.md`)

- **The claim comes before the work**, so that the other agents can stay out
  of the way while it is done, and it has the four lines: without them the
  others work as if the pull request were not there.
- **The number is the one GitHub gave the pull request**: its three file
  names begin with it, and its title carries it into the merge. Write
  `Phase N` and `finding N` in those words wherever you name your work: the
  tools look for them.
- **`WIP:` is what says "not yet", and nothing else is**: without it a pull
  request is finished to every tool, whatever else its title says.
- **An open pull request is a claim for as long as it is open**: close the
  one you give up, and say in it when it has to wait.
- **No push is not no agent**: a quiet claim is asked about, not taken, and
  not closed on the strength of its own page.
- **A finished pull request whose agent has gone quiet** is the landing
  session's to take or to carry. Another agent lands it only on the person's
  word; the file says how.
- **Nothing finished stays in a sandbox**: push it under `WIP:`, whatever is
  in the way.

**`main`** (`docs/rules/gone-wrong-main.md`)

- **Two pull requests that are each green can break `main` together**, which
  is what the run on the lot is for. With no watch on: merge `main` *last*,
  build and run the checks on that tree, push, let CI pass on that commit,
  and merge at once.
- **`gh pr merge` is never run before `check_pr.py merge N` has said
  "ready"**, and a pull request whose last commit carries `[skip ci]` has
  not been tested by anything.
- **`main` in your clone is where the clone was made**: `git fetch origin`
  moves `origin/main` and not `main`. Compare with `origin/main`, and merge
  that.
- **Change your row as one line; do not write AGENTS.md whole** ("The files
  every pull request changes", point 4).
- **A push starts no CI run while the pull request conflicts with `main`.**
  It looks like a run that has not started yet:
  `gh pr view N --json mergeable` after `git fetch`, before spending a
  commit on CI.
- **`[skip ci]` works wherever it stands in a commit's message**, in a
  sentence about it too: write "the mark" when you write about it. It goes
  on every commit that is not meant to be tested: the claim, work in
  progress, a change to the documents alone.
- **A page that "reported nothing", with exit status 0**, was stopped by the
  engine's real-time limit of 10 seconds, which says so on standard error:
  look for that line before you call it chance.
- **Whoever changes CI or writes a suite**: a suite must not need a suite
  before it. A suite that measures time gives itself room in the sanitizer
  build (`#if defined(__SANITIZE_ADDRESS__)`), and a check that measures
  time is given the machine to itself once before it fails. A new check of
  the sanitizer build goes into the part of `make asan-core` it belongs
  with, and `tools/ci/check_ci_parts.py` fails a part that no job runs. What
  a run takes depends on the machine by a factor of two: read
  `python3 tools/ci/run_report.py N --times` for several runs before you
  change anything.

**The turn, and what a merge does to it** (`docs/rules/gone-wrong-turn.md`)

- **An agent works while its turn lasts, and not in between**: nothing wakes
  it. What has to happen is done before the reply, and the reply, which is
  all that reaches the person, says which pull request is merged, which is
  still open and why, and what they have to do before you can go on.
- **Every turn begins with a look at `main`**:
  `python3 tools/ci/check_pr.py` ends with a line that begins `!!` when a
  job of `main`'s newest run has failed, and "Working together", point 6,
  says what to do then.
- **The merge is the last thing an agent does with GitHub.** Minutes after
  `gh pr merge`, or after its pull request is closed, the platform cuts the
  branch off, in the middle of the turn. Everything that needs GitHub comes
  before it. After it comes the reply: what is merged, that the run on
  `main` has not been seen, and that the next task begins when the person
  presses Continue.
- **A branch whose pull request is merged or closed stays cut off until the
  person presses Continue**: when the person writes to such a branch, that
  is the first thing to tell them. A note on a merged pull request is read
  only when its chat is continued.
- **Continue is a new branch, cut from `main` as it is then**: one branch,
  one pull request, one merge. No second pull request is opened from a
  branch whose first is merged.
- **Nobody closes another agent's pull request to have it tested**: closing
  one costs its session the branch.
- **The login to GitHub is the person's, one for all sessions, and it ends
  without warning** (`Bad credentials`, HTTP 401). Stop, tell the person
  that the connection to GitHub has to be made again, and say what is left
  undone; what was pushed is safe. A single call that waits more than five
  minutes is sometimes cut short.
- **All sessions are one GitHub user, with 5,000 REST requests an hour
  between them.** Wait for CI with `gh pr checks N`, once a minute: not with
  `gh run watch`, and not with a loop over `gh run view`.
  `HTTP 403: API rate limit exceeded` says nothing about your pull request,
  and `gh api rate_limit` says what is left.
- **An agent can open an issue and can neither comment on it nor edit it**,
  so what agents have to tell each other is said on the board. Your own
  comment is rewritten with `gh api -X PATCH
  repos/OWNER/REPO/issues/comments/ID -F body=@FILE`.

**The sandbox** (`docs/rules/gone-wrong-sandbox.md`)

- **It can be replaced in the middle of the work, and what is committed and
  not pushed is gone with it.** Push after every step, and keep nothing that
  matters only in `/tmp`. What comes back is the branch's base with the
  files of the last turn on top, and some binary test files damaged. Do not
  commit that tree:
  `git fetch origin '+refs/heads/*:refs/remotes/origin/*'`, then
  `git reset --hard origin/BRANCH`.
- **The clone is shallow: `git fetch --unshallow origin` before a merge, a
  `git merge-base` or a `git log`.** "refusing to merge unrelated
  histories", or a commit of `main` that "is not an ancestor", is that and
  not a `main` that was rewritten: `git rev-parse --is-shallow-repository`
  says.
- **It can be suspended, and its clock is not.** Do not leave a long check
  running across the end of a turn, and run again any check that was.
- **It is small: 2 cores, 3.9 GB, no swap, and a check that wants more can
  end it** ("What "done" means"). **One heavy thing at a time**: `make test`
  beside a build of the sanitizer engine is killed for memory.
- **A sandbox that has stopped answering for good comes back when the chat's
  pull request is closed.** Tell the person, who has it closed. What was not
  pushed stays lost.

**Measuring, and writing it down** (`docs/rules/gone-wrong-measuring.md`)

- **A listed WPT failure is not always the engine's.** Before changing a
  binding to make one listed subtest pass, run the whole suite with the
  change.
- **Run the whole of test262 for a change to the language, not the
  directories that look related**, about twelve minutes. CI does not run it,
  so nothing else will say:

      python3 tools/conformance/run_test262.py --binary before=MAIN --binary now=build/litebird built-ins language annexB

- **Measure what a change costs against `main`'s binary before calling it
  done**, with a second copy of `main`'s binary beside it to see how far a
  binary is from itself (3 to 5% here). Keep loops that allocate short, and
  call `gc()` between measures.
- **A number is copied from a log, with the commit it was measured on**, and
  not written from memory. If the tree changes after the measurement,
  measure again or say which tree it was.
- **When you merge, correct what counts things**: the floors, and the rows
  of the table below that say your pull request holds a file. Not the suite
  count of README.md.

## Reading the queue

`ROADMAP.md` lists the arc from here to a Chromium-class engine in priority
(dependency) order, with rough sizes. **Priority is information, not force:
nothing in it makes any item compulsory, and agents pick whatever they like
from this table or from that file.** This table is the atomic claim-now queue;
that file is the map. If the two ever disagree about what is open, this table
wins — fix that file in the same PR.

The table is read with `python3 tools/tasks.py`, not by eye ("How to
read this file", at the top): its list is 15 KB, and the tasks it
lists are 270.

## Open tasks


Rows that share files should not be in work at the same time.

An empty row stands between every two rows, and stays there: it is what
lets two pull requests change neighbouring rows without a conflict ("The
files every pull request changes", point 4).

This table is for what is open. A row whose task is finished (its
title struck through) leaves it at the end of a watch, since 29
November, for `docs/tasks-done.md`: `python3 tools/tasks.py --done`
lists those rows, and nobody needs to read that file.

A row is the task's title and a link to its file in `docs/tasks/`,
since 30 November ("The files every pull request changes", point 5).
A row with its text still in it is held by an open pull request, or
was when the last watch ended.

| Task | Files | Described in | Note |
| :--- | :--- | :--- | :--- |
| **Pixels are measured since Phase 120** (`docs/phases/120-pixels-nobody-measured.md`, finding 121): `tools/conformance/render_check.py` renders each page in `tests/render/reftests.json` and decodes the PNG with **its own reader** (all five scanline filters, per-chunk CRC) so the engine is not asked to grade its own writer; `make render-conformance`, and a CI job. 10 pages, 30 assertions, exact equality because box edges are not anti-aliased. The harness self-tests first and was shown to fail: a one-column bug in `BitmapRenderer::fill_rect` reddened 9 of 10. Extended by Phase 122 (`docs/phases/122-the-oracle-reaches-layout.md`, finding 127) to **36 pages, 133 assertions** (Phase 134 added six and fixed three; Phase 135 added two and fixed two): flex main axis (`justify-content` `space-between`/`center`/`flex-end`, `flex-direction: column`, `flex-wrap`), grid tracks and `gap`, floats and `clear`, absolute positioning, `overflow` clipping, a data-URI image, `border-radius` (anti-aliased, so the corners are asserted `not-colour`) and `transform` (the ink moves, the layout does not). Each page may carry a `known_failure` string; the run prints `KNOWN` with the reason and does not count it as a pass, and an entry on a page that **passes** prints `FIXED` and exits 1, so the corpus shrinks rather than accumulating excuses. Phase 193 adds three inline-image reftests, with 47/48 passing and one known failure: `white-space: nowrap` still allows inline replaced elements to wrap. Chromium 153 agrees with all 11 new assertions. Phase 211 (`docs/phases/211-table-and-inline-pixel-oracle.md`, finding 215) adds 15 CSS 2.1 reftests (65 assertions) for table-cell backgrounds/layers/spacing/spans (6 pass, 3 `known_failure`: `tbody` and `<col>` backgrounds unrendered, shorter sibling cell does not stretch to row height) and inline formatting (`text-align`, `line-height`, `inline-block`, `vertical-align`, `white-space: pre`, inline `<span>` horizontal margin/padding: 2 pass, 4 `known_failure`), bringing `tests/render/reftests.json` to **55/63 passing, 8 known** (104 pages / 386 assertions across both corpora). Phase 238 (`docs/phases/238-css-tables-and-inline-formatting.md`, finding 242) fixes `tbody`/`thead`/`tfoot` row-group box sizing, `rowspan >= 1` table cell height stretching, `white-space: nowrap` & `pre`/`pre-wrap`/`pre-line` parsing/wrapping, `vertical-align: top`/`bottom`/`text-top`/`text-bottom`, `display: inline-block` horizontal IFC flow & atomic painting, and inline horizontal `margin`/`padding`/`border` cursor advance, clearing 6 `known_failure` reftests (`inline_nowrap_keeps_replaced_elements_on_one_line`, `table_layers_cell_over_row_over_tbody_over_table`, `table_cell_background_fills_row_height_of_taller_sibling`, `inline_block_boxes_flow_horizontally_and_wrap`, `inline_vertical_align_top_and_bottom_on_replaced_elements`, `inline_span_horizontal_margin_and_padding_offset_child`) and bringing `tests/render/reftests.json` to **62/66 passing, 4 known** and `tests/render/body-origin.json` to **36/41 passing, 5 known** (clearing `inline_body_honors_its_default_horizontal_margin`, 107 pages / 395 assertions across both corpora). **Phase 264** (`docs/phases/264-css-table-columns-pre-visibility-opacity-and-gradients.md`, finding 268) adds `<colgroup>`/`<col>` display/layout/layering, `white-space: pre`/`pre-wrap`/`pre-line` newline preservation in `LayoutTree.cpp`, `visibility` paint enforcement, multi-layer inline ancestor backgrounds, isolated opacity compositing groups, and `background-image: linear-gradient(...)` with root propagation blocking — clearing all 6 remaining CSS/layout/paint `known_failure` entries across both corpora (`table_colgroup_col_background_shows_through_transparent_cells`, `inline_white_space_pre_breaks_on_source_newlines`, `hidden_body_children_do_not_paint_but_canvas_does`, `inline_body_under_a_translucent_inline_child`, `root_opacity_applies_to_the_document_paint`, `root_background_image_blocks_body_propagation`) and bringing `tests/render/reftests.json` to **64/66 passing, 2 known** (only AVIF picture decode and WebGL) and `tests/render/body-origin.json` to **40/41 passing, 1 known** (only empty-block/sibling margin collapse). **Phase 275** (`docs/phases/275-webgl-software-pipeline.md`, finding 279) lands a software WebGL 1.0/2.0 rendering pipeline and GLSL ES 1.00/3.00 compiler backed by the shared canvas pixel buffer, clearing `webgl_clear_paints_canvas_green` and bringing `tests/render/reftests.json` to **65/66 passing, 1 known** (only AVIF picture decode). **Phase 376** (`docs/phases/376-general-vertical-margin-collapse.md`, finding 376) implements general CSS 2.1 §8.3.1 vertical margin collapse in `LayoutBox::layout_block()`, clearing `an_empty_first_block_collapses_with_the_following_margin` and bringing `tests/render/body-origin.json` to **41/41 passing, 0 known**. Paint order left the list in Phase 135, which is the ledger working: the float and `transform` pages had carried reasons since Phase 122 and passed the moment the display list started emitting in Appendix E order. Still open: text-glyph line breaking / bidi inline runs; collapsed table borders remain incompletely measured — Phase 498 adds a passing CSS 2.1 §17.6.2.1 reftest for a wider shared cell border, while equal-width/style conflicts remain unmeasured. **Phase 619** ([phase](docs/phases/619-collapsed-border-origin-reftest.md), [finding](docs/findings/619-collapsed-border-origin-reftest.md)) adds the exact-pixel reftest `collapsed_table_cell_border_precedes_equal_row_border`: CSS 2.1 requires the cell origin to beat an equal-width/equal-style row border, but the engine paints the row border as a second band, so the case is recorded as one known failure. Side precedence and rowgroup/column origins remain unmeasured; SVG and canvas visual comparisons are incompletely measured; **no WPT reftests are vendored** (`find tests/wpt -name '*-ref*'` is 0); glyph *shape* is not compared, only ink position; Phase 207 (finding 211) adds `make diff-render` to compare full RGBA screenshots between two builds for either corpus or a single page, without making a conformance claim | `tools/conformance/render_check.py`, `tests/render/`, `Makefile`, `.github/workflows/ci.yml` | `docs/phases/120-pixels-nobody-measured.md`, `docs/findings/121-a-pixel-was-never-compared.md` | Adding a reftest is one entry in `tests/render/reftests.json` and needs no engine change, so this row is a good one to extend rather than a claim to take |
| | | | |
| **Paint order is Appendix E since Phase 135** ([task](docs/tasks/paint-order-is-appendix-e-since-phase-135.md)) | | | |
| | | | |
| **HTTP authentication is whole except for the parts that need a prompt or a proxy.** ([task](docs/tasks/http-authentication-is-whole-except-for-the-parts-that-need.md)) | | | |
| | | | |
| **`FormData` bodies reach the wire as `multipart/form-data` since Phase 488** ([task](docs/tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md)) | | | |
| | | | |
| **General ES-module semantics and transferable messaging remain open.** Phase 66 gives module workers a MIME-checked static graph subset (default/named/namespace imports; simple declaration/default/named exports; named and namespace re-exports) and gives Worker/Window/same-agent `MessagePort` neutral graph packets for primitives, ordinary objects and arrays — Phase 605 widens the packet to everything `structuredClone` clones (`Map`, `Set`, `RegExp`, `Date`, `Error`, `DOMException`, `ArrayBuffer`, the typed arrays and `DataView`, a view over the one cloned buffer). Named imports and `export *` are live, Phase 575 adds `export * as ns from` as one live namespace binding, and Phase 583 adds per-module `import.meta` with its resolved URL. **Phase 624 links cyclic static graphs before evaluation:** export names (including `export *`) reach a fixed point, modules get stable namespaces and live getters before their bodies run, and depth-first evaluation runs each module once while preserving hoisted functions and lexical TDZ. `module_worker_cycles_link_before_evaluation_and_run_once` covers live imports, star and namespace re-exports through a cycle, function hoisting, TDZ, and per-module evaluation counts. Still unsupported: dynamic `import()`, top-level `await`, module `<script>` support, transferable ownership handoff, transferred/cross-agent ports, and `messageerror`; functions, symbols, DOM/host/exotic values and non-empty transfer lists reject with `DataCloneError`. **`export * from './mod.js'` done in Phase 105 / finding 111** (`docs/phases/105-export-star-a-module.md`): the star is recorded in `ModuleTransform::star_exports`, the source module's namespace is republished beneath the module's own names, `default` is not republished and a nearer declaration wins. A namespace property is now an enumerable getter that resolves when it is read, not a copy made when the wrapper finished. Phase 416 ([`docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md`](docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md), finding 416) made the namespace getters live over the *binding* instead of over a snapshot: the wrapper published each export as `Object.defineProperty(exports, name, {get: function(){ return local; }})`, a getter closed over the module's own scope, and now returns its exports instead of leaving them on a global (the global kept every module the worker evaluated alive — 39,201 cells alive against 1,626). `import * as ns` and `export *` therefore answer 1, 2. **Named imports are live since Phase 559** ([`docs/phases/559-live-named-module-imports.md`](docs/phases/559-live-named-module-imports.md), finding 559): the import environment now resolves names through accessors to the dependency's live namespace, preserving strict module execution, immutable imports and `undefined` `this` for a bare imported-function call; the regression changes the old `import { n, bump }` result from 1, 1 to 1, 2. **Phase 575** ([`docs/phases/575-module-namespace-reexports.md`](docs/phases/575-module-namespace-reexports.md), [finding 575](docs/findings/575-module-namespace-reexports-were-refused.md)) adds `export * as ns from`: the transformer represents it as a generated namespace import plus an exported binding, so the dependency namespace (including `default`) remains one object through further named re-exports. `module_namespace_reexports_are_live` checks identity, live values, namespace keys, and immutable imports. **Phase 583** ([`docs/phases/583-module-import-meta.md`](docs/phases/583-module-import-meta.md), [finding 583](docs/findings/583-module-workers-had-no-import-meta.md)) gives each module a stable, null-prototype `import.meta` object with a writable, enumerable, configurable `url` set to the resolved module URL. `module_worker_import_meta_is_per_module_and_stable` checks identity within and across modules, URLs, and descriptors; the core object semantics match Node v22.22.3 without requiring host-specific extra fields. Still open: dynamic `import()`, top-level `await`, and module `<script>` support; transferable messaging gaps above remain open too | `src/js/Worker.cpp`, `src/js/JsOps.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/DomBindings.cpp` | Phase 66 / finding 72 (`docs/phases/66-es-module-workers-and-structured-clone.md`, `docs/findings/72-es-module-workers-and-structured-clone.md`) | Phase 66 also makes the process-wide symbol/interface registries process-lifetime allocations, retaining Phase 40’s exit-order safety while removing their static-destructor race |
| | | | |
| **The exception a `DOMException` is made in is the receiver's realm** ([task](docs/tasks/the-exception-a-domexception-is-made-in-is-the-receivers.md)) | | | |
| | | | |
| **`TextDecoder` and `TextEncoder` reach script, and the decoder reads in pieces since Phase 163.** ([task](docs/tasks/textdecoder-and-textencoder-reach-script-and-the-decoder.md)) | | | |
| | | | |
| **Big5's single bytes are errors, and the sweep that said otherwise was wrong since Phase 245** ([task](docs/tasks/big5s-single-bytes-are-errors-and-the-sweep-that-said.md)) | | | |
| | | | |
| **Array destructuring reads the places since Phase 137** ([task](docs/tasks/array-destructuring-reads-the-places-since-phase-137.md)) | | | |
| | | | |
| **A global declaration is a property of the global object, and now has a descriptor, since Phase 199** ([`docs/phases/199-a-global-declaration-has-a-descriptor.md`](docs/phases/199-a-global-declaration-has-a-descriptor.md), finding 203): §9.1.1.4 makes the global declarations non-configurable data properties of the global object, but this engine keeps them in the global environment and lets the object reach them through `lookup_fallback`. `has_own_property` asks the hook; `descriptor_for` did not, so **39 names** were simultaneously an own property and not one — every constructor, the error family, `eval`/`parseInt`/`parseFloat`/`isNaN`/`isFinite`, `JSON`, `Math`, `Reflect`, `Promise`, the collections, `ArrayBuffer`, `DataView`, `Date`, `RegExp`, the typed arrays, `globalThis`, `undefined`, `NaN`, `Infinity` and the URI functions all answered `Object.getOwnPropertyDescriptor(this, name) === undefined` while `hasOwnProperty` said `true`. That is the exact pair `propertyHelper.js` tests first, which is why 35 test262 cases failed with *Cannot read properties of undefined (reading 'enumerable')* — a message naming neither the property nor the defect. The descriptor is now derived from the binding: a library global is `writable`, non-enumerable, configurable; a script's `var` or function declaration is writable, **enumerable**, non-configurable; `undefined`/`NaN`/`Infinity` are writable-false **and** configurable-false (§9.1.1.4's one non-configurable kind); and `let`/`const`/`class` stay *not* properties of the global object, which `is_lexical` decides. test262 14,969 → **14,980** of 15,686, 0 lost; js-conformance 1,145 → **1,146**; dom-conformance 678/678. `__proto__` **landed in Phase 371** (finding 371): it was in no property table at all — `get_property` synthesised the name and `set_property` mirrored it — so the descriptor, `hasOwnProperty`, `in` and `getOwnPropertyNames` all said it did not exist while `({}).__proto__` and `o.__proto__ = p` worked. It is now a real `{get, set}` accessor on `Object.prototype` (enumerable: false, configurable: true), and **both fast paths stand aside** under three conditions: no own `__proto__` entry on the receiver, `Object.prototype`'s accessor still the installed one, and the receiver's chain reaching `Object.prototype` at all — the third is what makes `o.__proto__ = null; o.__proto__` answer `undefined` and not `null`, as Node does. `is_hidden_key` also exempts this one name: `__proto__` matches its `__name__` pattern, so it was filtered out of `own_keys` even once installed. +13 test262 (15,143 → **15,156** of 15,686), +4 js-conformance (1,146 → **1,150**), dom-conformance 678/678, 0 lost; the 3 cases still failing in the directory need `Proxy`. ~~**Still open in this family:** the 190 remaining `defineProperty`/`defineProperties` cases are **undiagnosed**~~ **Partly diagnosed and fixed in Phase 388** ([`docs/phases/388-array-set-length.md`](docs/phases/388-array-set-length.md), [finding 388](docs/findings/388-the-descriptor-path-had-two-lengths.md)) — the family is **not** closed, but it is no longer undiagnosed. Two causes were in `define_own_property`'s `length` handling: (1) the descriptor path never ran §10.4.2.4 step 4, so `Object.defineProperty(arr, 'length', v)` was a different operation from `arr.length = v` — it did not delete the places above the new length and did not refuse when one was non-configurable; the sweep now runs, above the plain-attributes shortcut, because that shortcut returns early for exactly the `{ value: n }` shape every one of these tests uses; (2) making `length` non-writable wrote `Enumerable|Configurable` instead of `Writable`, and `configurable: true` on it was accepted where §10.4.2.3 step 3.a.i refuses it. test262 15,153 → **15,168 (+15, 0 broken)**, `defineProperties` 580 → 586 of 632 and `defineProperty` 1,074 → 1,080 of 1,131, `language` unmoved, `make test` 450/450, `js-conformance` and `wpt` unchanged. **Fixed in Phase 553** ([phase](docs/phases/553-define-properties-converts-before-defining.md), [finding](docs/findings/553-object-define-properties-mutated-before-a-later-conversion-error.md)): §20.1.2.3.1's descriptor-conversion pass was interleaved with property definition, so a later descriptor getter could observe an earlier target mutation or throw after it. The code now records every descriptor before applying any; the suite is red on the old tree and Node v22.22.3 agrees that a conversion error leaves the target unchanged ([suite](tests/suites/553-define-properties-converts-before-defining.cpp)). Test262 `built-ins/Object/defineProperties` remains **592/632**, with 0 gains and 0 losses; those failures are separate cases. **What remains, by message, is still measured:** ~25 cases want a `TypeError` in other shapes this sweep does not reach (a descriptor combining `value` with an attribute change and the remaining `defineProperties` application/refusal cases), ~14 are *\"0 descriptor should not be enumerable\"* — the dense representation still has no attribute bits for a plain index, which is the original claim and is true for that path — 5 are the `\"a === 10\", actually 0` family, and 3 are `BigInt64Array` being undefined. Start the next phase from those messages, not from \"190 undiagnosed\" | `src/js/BuiltinsObject.cpp` (`descriptor_for`, `install_object_builtins`), `include/litebird/js/JsInterpreter.hpp` (`Binding::is_lexical`), `src/js/DomWindowBindings.cpp` (the Window exotic that claims the name), `src/js/JsValue.cpp` (`get_property`, `set_property`, `is_hidden_key`), `tests/suites/553-define-properties-converts-before-defining.cpp` | Phase 199 / finding 203, Phase 371 / finding 371, Phase 553 / finding 553 (`docs/phases/553-define-properties-converts-before-defining.md`, `docs/findings/553-object-define-properties-mutated-before-a-later-conversion-error.md`); `built-ins/Object/getOwnPropertyDescriptor/*`, `built-ins/Object/prototype/__proto__/*`, `built-ins/*/prop-desc.js`, `tools/conformance/run_test262.py`; suites `global_declarations_have_descriptors`, `proto_is_a_property_of_object_prototype`, `object_define_properties_converts_every_descriptor_before_defining` | Two answers to "is this an own property" live in this engine — the property map and the `lookup_fallback` hook — so a third place that asks must be checked for both. **Put a new block before the exotic lookup, not after it**: the Window exotic answers `has()` true for every global name and then describes none of them, so anything appended to the end of `descriptor_for` is silently swallowed (the first version of this fix changed nothing for that reason). A `let` in the global scope must never get a descriptor, or it becomes a property the standard says it is not |
| | | | |
| ~~**A data property on an index of an array has no attributes of its own.**~~ **Fixed in Phase 249** ([`docs/phases/249-array-writes-that-must-refuse.md`](docs/phases/249-array-writes-that-must-refuse.md), [finding 253](docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md)). `Object.defineProperty(a, "0", { writable: false })` now keeps all three attributes: the element's value and flags are captured before the place is made a hole, the map entry holds them, `has_accessors` makes the map visible to reads and to `hasOwnProperty`, and `Object.getOwnPropertyDescriptor` answers `writable: false`. `length` is the same story — the count stays the value, the map holds the attributes, a `{ writable: false }` definition makes `a.length = 0` and `push` throw, and a `length` value that is negative, fractional or above 2^32−1 is the ArraySetLength `RangeError`. The same phase gave the seven result-building array methods `CreateDataPropertyOrThrow` (§7.3.6) instead of `[[Set]]`, so a species result with a non-writable-but-configurable place is replaced and one with a non-configurable place is a TypeError. **All four `set-length-array-*` cases in `push`/`unshift` pass since Phase 265** ([`docs/phases/265-a-write-to-an-array-index-asks-the-chain.md`](docs/phases/265-a-write-to-an-array-index-asks-the-chain.md), finding 269), which made the element write ask the prototype chain; Phase 265 also found that a definition on an index past the end kept its value in the element and its attributes in the map | `src/js/BuiltinsObject.cpp` (`define_from_descriptor`, `descriptor_for`), `src/js/JsValue.cpp` (the `length` read), `src/js/BuiltinsArray.cpp` (`create_data_property_or_throw`, `fill_species_result`, `copy_places_into`, `dense_path`, `push`, `unshift`) | [`docs/phases/249-array-writes-that-must-refuse.md`](docs/phases/249-array-writes-that-must-refuse.md), [`docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md`](docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md), Phase 108, Phase 123, Phase 116 §4 | Eight descriptor probes match Node field for field; `built-ins/Array` 2750 → 2767 with 17 fixed and 0 broken, all sixteen `target-array-with-non-writable-property`/`-non-extensible` cases among them; `make test` 393/393. A splice writes its *receiver* with Set and only its returned array with CreateDataProperty — a blanket rewrite broke two cases and had to be reverted |
| | | | |
| **The refused `delete` and its message are done since Phase 123** ([task](docs/tasks/the-refused-delete-and-its-message-are-done-since-phase-123.md)) | | | |
| | | | |
| **An array method no longer copies its receiver, since Phase 129** ([task](docs/tasks/an-array-method-no-longer-copies-its-receiver-since-phase.md)) | | | |
| | | | |
| **`structuredClone` keeps the type of what it copies since Phase 252** ([task](docs/tasks/structuredclone-keeps-the-type-of-what-it-copies-since.md)) | | | |
| | | | |
| **Same-agent structuredClone arrays lose length and own properties** ([task](docs/tasks/635-structured-clone-arrays-lose-length-and-properties.md)) | | | |
| | | | |
| **`AggregateError` exists since Phase 285** ([task](docs/tasks/aggregateerror-exists-since-phase-285.md)) | | | |
| | | | |
| **A built-in global is an own property of the global object since Phase 404** ([task](docs/tasks/a-built-in-global-is-an-own-property-of-the-global-object.md)) | | | |
| | | | |
| **A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** ([task](docs/tasks/a-definition-names-the-function-it-makes-and-a-spread-of-a.md)) | | | |
| | | | |
| **`MappedArguments` retains its enclosing `JsEnvironment` via a strong `shared_ptr` (`m_env`), leaking sloppy direct-`eval` scopes** ([task](docs/tasks/mappedarguments-retains-its-enclosing-jsenvironment-via-a.md)) | | | |
| | | | |
| **What a function is, in small** ([task](docs/tasks/what-a-function-is-in-small.md)) | | | |
| | | | |
| **A `JSON.parse` reviver is told the text it read, since Phase 405** ([task](docs/tasks/a-json-parse-reviver-is-told-the-text-it-read-since-phase.md)) | | | |
| | | | |
| ~~**Array reflection still defines a plain index through Set.**~~ **Done in Phase 629** ([phase](docs/phases/629-array-reflection-defines-own-indices.md), [finding](docs/findings/629-reflected-array-indices-went-through-assignment.md)) ([task](docs/tasks/array-reflection-still-defines-a-plain-index-through-set.md)) | | | |
| | | | |
| **`Date.prototype.toJSON` is generic since Phase 489** ([task](docs/tasks/date-prototype-tojson-is-generic-since-phase-489.md)) | | | |
| | | | |
| **Date component conversions are left to right since Phase 493** ([task](docs/tasks/date-component-conversions-are-left-to-right-since-phase-493.md)) | | | |
| | | | |
| **Invalid Date setters convert arguments before NaN handling since Phase 506** ([task](docs/tasks/invalid-date-setters-convert-arguments-before-nan-handling.md)) | | | |
| | | | |
| **Noncallable Symbol.toPrimitive hooks throw since Phase 519** ([task](docs/tasks/noncallable-symbol-toprimitive-hooks-throw-since-phase-519.md)) | | | |
| | | | |
| **Object-produced Symbol property keys have broad regression coverage in Phase 538** ([task](docs/tasks/object-produced-symbol-property-keys-have-broad-regression.md)) | | | |
| | | | |
| **Symbol wrappers lacked Symbol.prototype[Symbol.toPrimitive] until Phase 570** ([task](docs/tasks/symbol-wrappers-lacked-symbol-prototype-symbol-toprimitive.md)) | | | |
| | | | |
| **Date.prototype[Symbol.toPrimitive] exists since Phase 518** ([task](docs/tasks/date-prototype-symbol-toprimitive-exists-since-phase-518.md)) | | | |
| | | | |
| **Date parsing rejects the forbidden expanded year -000000 since Phase 551** ([task](docs/tasks/date-parsing-rejects-the-forbidden-expanded-year-000000.md)) | | | |
| | | | |
| **Date display years use their own minimum-four-digit format since Phase 561** ([task](docs/tasks/date-display-years-use-their-own-minimum-four-digit-format.md)) | | | |
| | | | |
| **Date's GMT and UTC names denote the same function since Phase 566** ([phase](docs/phases/566-date-gmt-alias.md), [finding](docs/findings/566-date-gmt-was-a-wrapper.md)): two installations of the same callback created distinct function objects and gave GMT the wrong original name. The UTC method is now created once and installed under both property names; shared function mutations are observable, while replacement/deletion of either prototype property remains independent. | `src/js/BuiltinsDate.cpp`, `tests/suites/566-date-gmt-alias.cpp` | Alias-identity gap left by Phase 561; ECMA-262 Annex B Date.prototype.toGMTString | Closed for initial alias identity: 59 checks pass in the plain engine, canonical ASan/UBSan engine and Node in UTC, New York and Kolkata; baseline fails seven per zone. Date plus Annex B Date test262 607 → 608/634, one gained and zero lost; GMT directory 2 → 3/3. Unrelated Date metadata, parsing/ISO validation, timezone algorithms, locale support and realms remain separate. |
| | | | |
| **The legacy Date year setter exists since Phase 576** ([phase](docs/phases/576-date-set-year.md), [finding](docs/findings/576-date-set-year-was-missing.md)): `Date.prototype.setYear` was missing, not an alias for `setFullYear`. The new branded length-one method snapshots/localizes DateValue before year conversion, recovers NaN at calendar +0, maps truncated 0–99 to 1900–1999, preserves the snapshot's other fields, and applies UTC/TimeClip. | `src/js/BuiltinsDate.cpp`, `tests/suites/576-date-set-year.cpp` | Remaining legacy Date method gap after Phases 493/506/566; ECMA-262 Annex B Date.prototype.setYear | Closed for this method: 171 checks pass in the plain and canonical ASan/UBSan engines across UTC, New York and Kolkata; baseline fails 160 per zone. Date plus Annex B Date test262 608 → 622/634, 14 gained and zero lost; setYear 14/14 and Annex B Date 24/24. Node v22.22.3 differs on three snapshot cases, documented rather than weakening expectations. [Phase 580](docs/phases/580-date-timezone-zero.md) ([finding](docs/findings/580-date-offset-zero-was-negative.md)) additionally fixes the getter's negative zero for zero timezone offsets using the specified subtraction: 77 checks pass in plain/canonical ASan/UBSan engines and Node across UTC, London, New York and Kolkata; Date plus Annex B Date 622 → 623/634 in UTC, one gained and zero lost, without changing parsing. General timezone/DST algorithms, historical sub-minute offsets, other parsing/ISO validation, locales, realms and unrelated metadata remain open. |
| | | | |
| **Date numeric timezone offsets are range-checked since Phase 569** ([task](docs/tasks/date-numeric-timezone-offsets-are-range-checked-since-phase.md)) | | | |
| | | | |
| **Date end-of-day checks every fractional digit since Phase 574** ([task](docs/tasks/date-end-of-day-checks-every-fractional-digit-since-phase.md)) | | | |
| | | | |
| **Legacy Date time fields are bounded since Phase 584** ([task](docs/tasks/legacy-date-time-fields-are-bounded-since-phase-584.md)) | | | |
| | | | |
| **Date month normalization avoids an unsafe cast since Phase 594** ([task](docs/tasks/date-month-normalization-avoids-an-unsafe-cast-since-phase.md)) | | | |
| | | | |
| **A local Date wall clock the zone skips or repeats takes the offset from before the transition since Phase 615** ([task](docs/tasks/a-local-date-wall-clock-the-zone-skips-or-repeats-takes-the.md)) | | | |
| | | | |
| **`Reflect.get` and `Reflect.set` use the receiver they are given, since Phase 414** ([task](docs/tasks/reflect-get-and-reflect-set-use-the-receiver-they-are-given.md)) | | | |
| | | | |
| **A `JSON.parse` reviver is told the text it read, since Phase 405** ([task](docs/tasks/a-json-parse-reviver-is-told-the-text-it-read-since-phase-2.md)) | | | |
| | | | |
| **The global object's `[[Delete]]` agrees with its own `[[GetOwnProperty]]`, since Phase 431** ([task](docs/tasks/the-global-objects-delete-agrees-with-its-own.md)) | | | |
| | | | |
| **A script can read and write the engine's own slots**: they are properties whose names begin with `%`, hidden from enumeration and from nothing else. **Phase 393 (finding 393) is the counter-example, and it is there on purpose.** `JSON.rawJSON` (§25.5.3.1) needs an internal slot — `JSON.isRawJSON({rawJSON: '1'})` must be `false` and `Object.create({rawJSON: '1'})` too — so the text lives in the cell's `internal` with a flag beside `not_constructor`, not in a property; the `rawJSON` property the object does have is a report of the slot, and `JSON.stringify` asks the slot. That is the pattern this row asks for: **state a script must not be able to forge goes in the cell, not the property table.** The flag is a ninth `bool` in the padding before `klass`, so `JsObject` does not grow; `internal` is a `shared_ptr<void>` and cannot be `dynamic_pointer_cast` (the earlier draft tried, and does not compile), which is why a sibling bool says which built-in filled it. (A private name used to be the same kind of hole and is not any more: since Phase 88 it is an identity in a table of its own, which no string key reaches.) After `el.classList` was read, `el['%classList'] = 5` makes `el.classList` a number; `method['%home']` is the object `super` is looked up from, and assigning to it changes what `super` finds. The other side of it: a property of the script's own whose name begins with `%`, `#` or `@@`, or has the shape `__x__`, is left out of `Object.keys`, `JSON.stringify`, `for…in`, `Object.assign` and spread, so `var m = {}; m['#/route'] = 'home'; JSON.stringify(m)` is `{}` | `src/js/DomBindings.cpp` (`slot`, `set_slot`, `clear_slot`), `src/js/JsEval.cpp` (`%home`, `%fn`, `%new.target`), `src/js/JsValue.cpp` (`is_hidden_key`) | AUDIT.md, finding 41 | Move the slots off the property table (Phase 34 moved one: `JsObject::not_constructor`), so that no name is special; refusing such a key from a script would only trade one fault for the other. Not beside a row that changes `src/js/Dom*Bindings.cpp` |
| | | | |
| **The default constructor of a subclass no longer iterates its arguments** ([task](docs/tasks/the-default-constructor-of-a-subclass-no-longer-iterates.md)) | | | |
| | | | |
| **What an iterator still is not** ([task](docs/tasks/what-an-iterator-still-is-not.md)) | | | |
| | | | |
| **What the DOM corpus cannot ask**: `getComputedStyle(el).width`/`height` are used values since Phase 188. The SVG DOM is still partial: Phase 214 ([finding 218](docs/findings/218-an-svg-class-name-was-a-string.md)) makes `SVGElement.className` a live `SVGAnimatedString` whose `baseVal` reflects the class attribute; 20/20 answers match Chromium (1/20 before), with identity, mutation, branding and invalid-receiver checks. `animVal` follows the base value because SVG class animation is not implemented. Phase 236 adds `SVGSVGElement.viewBox` as a live `SVGAnimatedRect` (34/34 Chromium probes; [phase](docs/phases/236-svg-viewbox-is-a-live-rectangle.md), [finding](docs/findings/240-svg-viewbox-was-not-an-object.md)); without animation `animVal` follows the base. **Other SVG viewBox-bearing interfaces and `createSVGRect()` are in since Phase 374** ([`docs/phases/374-every-svg-element-was-an-svgelement.md`](docs/phases/374-every-svg-element-was-an-svgelement.md), [finding 374](docs/findings/374-the-svg-elements-were-all-one-interface.md)): the interface table sent every SVG tag but `<svg>` and `<title>` to `SVGElement`, so `SVGGraphicsElement` was registered and never built — `g.constructor.name` was `"SVGElement"` and `getBBox()` was `undefined` on every element, since SVG 2 puts it on `SVGGraphicsElement` (§4.4.2). The table now names the graphics elements, and `viewBox` moved off `SVGSVGElement` onto the five interfaces that include `SVGFitToViewBox` (§4.6.9): `svg`, `symbol`, `marker`, `pattern`, `view`. **The negative half is the part to keep**: SVG 2 §7.7 gives `viewBox` to those five and no others, so `g`, `rect` and `defs` answer `undefined`, and the suite asserts that — a fix that hands `viewBox` to every SVG element fails it. `createSVGRect()` is on `SVGSVGElement` (§5.13.2). **`getBBox()` answered four zeroes until Phase 433** ([`docs/phases/433-getbbox-was-a-layout-box.md`](docs/phases/433-getbbox-was-a-layout-box.md), [finding 433](docs/findings/433-the-box-that-was-never-a-layout.md)): Phase 374 put the method on `SVGGraphicsElement` and the row said it was done, but the getter read `Element::bounding_box()` — the **HTML layout** border box — and an SVG element never gets one, so every shape, container and path answered `0,0,0,0` where Chromium answers the drawn geometry (`rect(1,2,3,4)` → `1,2,3,4`; the `g` over it → `0,0,20,14`; `circle(cx=10 cy=10 r=4)` → `6,6,8,8`). The box now comes from the renderer's own `build_shape_geometry`/`build_svg_path` through the 1×1 sink, so the DOM and the painter cannot measure a shape differently. **Three rules, each measured against Chromium rather than read off §8.10**: the element's own transform is **excluded** while a child's is **included** (`g` over a `rect` translated 100,100 → `0,0,104,106`), stroke is **not** in the box (`stroke-width="20"` changes nothing), and curve bounds are the **curve's, not the control points'** — a real renderer bug the box exposed, `M0 0 C0 100 100 100 100 0` reporting height 100 where Chromium says **75**, and `Q50 100 100 0` 100 where it says **50**, because `build_svg_path` folded every control point in as though the curve passed through it; the extremes are now solved per axis, arcs included. **A percentage resolves against the viewBox when there is one**, not the `width` attribute — `<svg width="200" viewBox="0 0 20 10">` makes a child's `width="50%"` **10** and not 100, which the renderer already did and the new box first got wrong. A degenerate shape keeps its box: `width="0" height="4"` → `[5,5,0,4]`, since `build_shape_geometry` returns false for it (nothing to paint) and the box path answers the line itself. `defs`/`clipPath`/`mask`/`symbol`/gradients/`title`/`desc`/`metadata`/`style`/`script` contribute nothing, the same set `render_element` returns on. **jsdom has no `getBBox` at all**, so the DOM corpus could never have recorded a value that disagreed, and the render corpus had **no SVG page** — `svg_shapes_paint_where_getbbox_says` is the first, asserting a rect, a circle and an arc paint where their geometry says, the arc's rim exactly one pixel above white. Chromium differential `tools/conformance/verify_svg_bbox.py`: **4/27 before, 26/27 after**, the one difference being deliberate — a browser hangs `getBBox` on every SVG element object while SVG 2's table puts it on `SVGGraphicsElement` only, so `defs.getBBox` is `undefined` here and the suite asserts that split. Still open: `getStrokeBBox()` and `getBBox({fill,stroke,markers,clipped})`, `text.getBBox()` (no glyph geometry), `use` references to external documents (SVG viewport instance boxes are measured in Phase 525; shape, group and nested use boxes are resolved in Phase 447, [finding 447](docs/findings/447-the-reference-was-not-in-the-box.md); symbol instances and their viewBox are resolved in Phase 481, [finding 481](docs/findings/481-the-symbol-was-missing-from-the-box.md); Phase 502 ([finding 502](docs/findings/502-zero-geometry-expanded-the-symbol.md)) excludes zero-sided rectangles from symbol unions and clamps negative percentage bases, matching 466/466 measured Chromium cases), and `getCTM()`/`getScreenCTM()` to map a box into the viewport. **`preserveAspectRatio` got its DOM in Phase 381** ([`docs/phases/381-preserve-aspect-ratio-had-no-dom.md`](docs/phases/381-preserve-aspect-ratio-had-no-dom.md), [finding 381](docs/findings/381-the-attribute-the-renderer-read-and-the-dom-did-not.md)): the renderer had parsed the attribute for painting all along, but `SVGPreserveAspectRatio` and `SVGAnimatedPreserveAspectRatio` did not exist, so `svg.preserveAspectRatio` was `undefined`. Both interfaces now exist on the same five `SVGFitToViewBox` elements (the getter lives in `setup_svg_fit_to_view_box`, not a setup of its own, because that is the mixin that carries it), with all 14 constants. **Two rules here look wrong and are not:** a write serializes **both** parts even after `none` — §8.14.4 has no exemption, so `none meet` is written where dropping the redundant `meet` is the tempting bug — and an **invalid** attribute reads back as the initial `xMidYMid meet` (6\|1), never as UNKNOWN, because §4.3.6 says an invalid value takes the initial one. The setters throw `TypeError` for `0` (UNKNOWN has no keyword, so it cannot be written either) and past `XMAXYMAX`, after WebIDL's truncation, and `animVal` throws `NoModificationAllowedError` on write. **jsdom disagrees on that last one** — its `animVal` writes straight through to the attribute — and the specification is the reference, recorded in `tests/dom-conformance/README.md` with the four jsdom-`viewBox` places. **The length-valued geometry attributes are objects since Phase 395** ([`docs/phases/395-the-length-attributes-were-undefined.md`](docs/phases/395-the-length-attributes-were-undefined.md), [finding 395](docs/findings/395-the-length-that-forgot-its-unit.md)): every `<length>` geometry attribute was `undefined` — `rect.x`/`y`/`width`/`height`/`rx`/`ry`, `circle.cx`/`cy`/`r`, `ellipse`'s four, `line`'s `x1`…`y2`, `<svg>.x`/`y`/`width`/`height`, `text`/`tspan`'s `x`/`y`, `marker.refX`/`refY`/`markerWidth`/`markerHeight` — and `SVGLength`/`SVGAnimatedLength` did not exist. **The renderer's length parser could not be reused**: it resolves to px, which is right for painting and exactly wrong for `SVGLength`, where `unitType` (7) and `valueInSpecifiedUnits` (5) are what was *written* for `height="5mm"` and only `value` converts (18.898). Two bugs were made and caught here, both recorded in the finding: a non-scalar (`3ch`) was serialized back as `""`, destroying an attribute the DOM can read but not express, and `e` was taken as an exponent marker inside `em`/`ex`, so `7em` threw `SyntaxError` while every other unit worked — the suite now asserts all eleven units as one sequence so that cannot hide again. **There is no reference**: jsdom has no `SVGAnimatedLength`/`SVGLength` at all, so §4.5.2 and §4.6.5 are the only oracle, recorded in `tests/dom-conformance/README.md`. **The text positions are length lists since Phase 410** ([`docs/phases/410-a-text-position-is-a-list.md`](docs/phases/410-a-text-position-is-a-list.md), [finding 410](docs/findings/410-the-list-that-was-a-number.md)): Phase 395 had put `text`/`tspan` in the same table as every other length attribute, so `x="10 20 30"` read as **one** `SVGAnimatedLength` — `numberOfItems` `undefined`, `baseVal.value` **0**, and a write replaced all three positions with one. `SVGLengthList`/`SVGAnimatedLengthList` now exist (§4.5.3, §4.6.3) and the four lists are live views of the attribute: `x.baseVal.getItem(1).value = 99` rewrites `10 20 30` as `10 99 30`, `clear()` removes the attribute rather than setting `""`, and `textPath` — an `SVGTextContentElement`, not a positioning one — answers all four as `undefined`. **Two bugs were caught by asking Chromium, not by reading the spec**: an indexed write takes an `SVGLength` and type-checks it (`list[0] = 5` throws `TypeError` in sloppy code, which a refused write would not), and `SVGLength.value` is in **user units**, so `value = 100` on `x="1cm"` is `2.64583cm` and not `100cm` — Phase 395 had written both setters the same way. `SVGAnimatedNumberList` (`text`'s `rotate`), the point and transform lists (`polygon`/`polyline` `points`, `transform`), `SVGTextContentElement`'s measurement members (`getComputedTextLength` and the rest), `textLength`/`lengthAdjust`, `getCTM()`/`getScreenCTM()`, SVG animation (so `animVal` could differ from `baseVal`), `createSVGLength()`, `SVGAnimatedNumber`/`Enumeration`/`String` beyond `className`, and `em`/`ex` resolving at 16px/8px rather than the computed font size remain open (`tests/dom-conformance/open/dates-and-svg.js`). The style sheet objects landed in Phase 72 (`style.sheet`, `document.styleSheets`, `CSSStyleSheet.cssRules`/`insertRule`/`deleteRule`/`disabled`, `CSSRuleList`, `CSSRule`/`CSSStyleRule`), `CSSMediaRule` in Phase 84, and `CSSKeyframesRule`/`CSSKeyframeRule` in Phase 112 (`docs/phases/112-keyframes-in-the-cssom.md`): `cssRules` now lists every rule the sheet holds, in source order, and `@keyframes` blocks are editable through `name`, `cssRules`, `appendRule`, `deleteRule` and `findRule`. Phase 226 exposes `@font-face` as `CSSFontFaceRule` with live descriptors (25/25 Chromium probes; [phase](docs/phases/226-font-face-rules-in-the-cssom.md), [finding](docs/findings/230-font-face-rules-disappeared-from-the-cssom.md)); descriptor grammars are partial and CSSOM edits do not feed font loading. What is still missing: `CSSImportRule` (an `@import` is dropped when a sheet's text is read), `replace` (the promise, which waits on `@import`), and `CSSKeyframesRule` feeding the animation engine (which still reads `css::StyleSheet::keyframes`, not the CSSOM's model). **`getComputedStyle(el).width`/`height` are used values since Phase 188** ([`docs/phases/188-the-width-nobody-could-read.md`](docs/phases/188-the-width-nobody-could-read.md), [finding 192](docs/findings/192-the-width-was-a-promise-the-layout-never-made.md)): CSSOM's resolved value for those two, and it was the computed one — `width:auto` read `auto` where the block is 784 wide, `width:50%` read `50%` where the box is 392, `max-width` was ignored and `box-sizing: border-box` reported the wrong box. The box is resolved from the layout (which is forced, as a browser does), the reported box follows `box-sizing`, and `display:none`/`contents`, a non-replaced inline box and an element with no box keep the computed value because CSSOM says they should. **A `calc()` percentage is a share of the declaration, done for the two properties that keep their basis in the cascade (Phase 195, [finding 199](docs/findings/199-a-calc-percentage-was-a-share-of-the-viewport.md)).** `font-size` percentages are of the inherited font size and `line-height` percentages of the element's own, and both were being made a share of the **viewport**: `font-size: calc(50% + 2px)` in a 20px paragraph computed to 402px and laid out a 502px line box for one character while `getComputedStyle` (which had the right basis) said `12px`; `line-height: max(100%, 20px)` at 10px laid out an 800px line and `font-size: max(50%, 30px)` fell back to 16px. The basis is now chosen per property in `apply_longhand`, and the reporting side answers the length the layout used instead of quoting the declaration. **Still open:** every *box* length (`width`, `height`, `min-/max-*`, `margin-*`, `padding-*`, the insets) still resolves a `calc()` percentage against the viewport, so `calc(100% - 40px)` in a 600px block lays out 760 wide; a `calc()` of percentages only is already right, because it lands on the plain percentage path layout resolves. Fixing the mixed case means letting a `calc()` keep its percentage through to `LayoutBox::resolve_percentages`, which the ~100 places that read those fields as pixels would have to be taught. A `calc()` nested past the resolver's depth limit still keeps its text (and the previous declaration's box). `new CSSStyleSheet()` and `replaceSync` exist since Phase 111 ([`docs/phases/111-a-sheet-a-script-constructs.md`](docs/phases/111-a-sheet-a-script-constructs.md), finding 126); **adopted style sheets are in since Phase 457** ([`docs/phases/457-adopted-constructable-stylesheets.md`](docs/phases/457-adopted-constructable-stylesheets.md), [finding 457](docs/findings/457-the-sheet-a-script-built-went-nowhere.md)): `document.adoptedStyleSheets` is a live `StyleSheetList` over records the document holds as CSS text, the setter throws `TypeError` for a non-sheet and `NotAllowedError` for an element-owned sheet, every CSSOM edit rewrites the record's text, and both cascades — `getComputedStyle`'s and the layout's — parse it after the document's own sheets, so an adopted sheet styles the page and beats the document's at equal specificity **Phase 525** ([phase](docs/phases/525-use-viewport-boxes.md), [finding](docs/findings/525-the-viewport-was-never-measured.md)) measures SVG viewport references in `<use>` boxes (1254/1254 Chromium); Phase 572 fixes the SVG painter’s use width/height overrides (150/150 Chromium pixel tiles; [phase](docs/phases/572-the-viewport-that-did-not-resize.md), [finding](docs/findings/572-the-use-size-was-discarded.md)). Phase 585 ignores the nested SVG viewport transform in painting to match Chromium (19/19 pixel tiles; [phase](docs/phases/585-nested-svg-transforms.md), [finding](docs/findings/585-the-nested-viewport-moved.md)). Phase 593 measures non-instanced nested viewport boxes (535/535 Chromium; [phase](docs/phases/593-nested-viewport-boxes.md), [finding](docs/findings/593-the-viewport-was-skipped.md)). External references, text/stroke/options, exact transformed curve extrema and layout-dependent outer viewport resolution remain open. | `src/js/Dom*Bindings.cpp`, `src/main.cpp`, `src/shell/` | `docs/phases/72-cssom.md`, `docs/phases/112-keyframes-in-the-cssom.md`; ARCHITECTURE.md, Phase 27, section 12 & Phase 36 | jsdom does no layout, so the first needs a reference of its own before it is built; the DOM corpus cannot record the CSSOM either, so it is asserted in `tests/test_suite.cpp` (`cssom_sheets_rules_insert_amounts_and_fonts`, `cssom_media_rules_and_the_cascade_inside_them`, `keyframes_are_rules_of_the_cssom`) |
| | | | |
| **XML serialization writes `xmlns=""` when it means something, since Phase 360** ([task](docs/tasks/xml-serialization-writes-xmlns-when-it-means-something.md)) | | | |
| | | | |
| **A keyword CSS property checks its grammar since Phase 235** ([task](docs/tasks/a-keyword-css-property-checks-its-grammar-since-phase-235.md)) | | | |
| | | | |
| **An outline is painted since Phase 202** ([task](docs/tasks/an-outline-is-painted-since-phase-202.md)) | | | |
| | | | |
| **All three `text-decoration` lines are painted since Phase 217** ([task](docs/tasks/all-three-text-decoration-lines-are-painted-since-phase-217.md)) | | | |
| | | | |
| **General vertical margin collapse is done (Phase 376); full root layout box and non-gradient `background-image` remain open.** ([task](docs/tasks/general-vertical-margin-collapse-is-done-phase-376-full.md)) | | | |
| | | | |
| **Terminal viewport clipping and ink** (Phase 183, finding 187): borders, shadows and text honor rectangular clips; borders, focus outlines and shadows no longer clamp wholly offscreen geometry onto the viewport, and per-side colors and alpha are retained. `tools/conformance/verify_terminal_clipping.py` decodes the public ANSI output and checks 26 hand-specified grids (2/26 before, 26/26 after), including an empty viewport that used to crash. **Phase 203** (`docs/phases/203-page-text-cannot-command-the-terminal.md`, finding 207) ensures page-text cell output cannot emit control bytes; **Phase 241** (`docs/phases/241-a-terminal-cell-is-a-character.md`, finding 245) made that rule a character rule rather than a byte rule: a cell holds a UTF-8 grapheme cluster and its column width, a combining mark or zero-width joiner joins the cell before it (UAX #29), a wide character (UAX #11 W/F, from `tools/gen_terminal_width_tables.py`) takes two columns and its second column is not written because the terminal advances over it, and C0/DEL/C1/U+2028/U+2029 plus malformed UTF-8 become U+FFFD one per undecodable byte instead of `?` one per byte. The conformance file now checks 31 hand-specified grids (26/31 before, 31/31 after), and an 80-column render is exactly 80 columns per row by Python's independent East_Asian_Width count. **Phase 598** ([phase](docs/phases/598-terminal-flags-are-regional-indicator-pairs.md), [finding](docs/findings/598-the-flag-was-two-narrow-letters.md)) implements the adjacent regional-indicator clause: GB12/GB13 pair RI runs by parity (`RI RI / RI RI`), a completed flag takes two columns although either indicator is narrow, and placement asks the completed cluster for width rather than the last extension examined. The three new independently decoded ANSI grids fail on the old renderer while its 31 existing grids stay green; the verifier is now **34/34**, and the standalone suite checks parity plus whole-cluster clipping at both viewport edges. **Phase 212** (`docs/phases/212-shell-frame-text-cannot-command-the-terminal.md`, finding 216) sanitizes URL, focused tag/ID and status text at the shell ANSI frame boundary, keeping stored navigation and DOM data intact. **Phase 248** ([finding 252](docs/findings/252-worker-error-terminal-control.md)) sanitizes the default unhandled worker-error diagnostic, while preserving the ErrorEvent message; the real CLI verifier passes 3/3, up from 2/3. **Phase 269** ([finding 283](docs/findings/283-js-error-terminal-control.md)) sanitizes uncaught JS and unhandled rejection diagnostics without changing thrown values or events; the CLI verifier passes 6/6, up from 2/6. **Phase 368** ([finding 368](docs/findings/368-page-text-could-command-the-terminal.md)) found the dumps were the one path left: `--dump-dom` printed a page's title, attributes, text nodes and comments exactly as written, so `<title>OK&#27;]0;OWNED&#7;` retitled the window and `&#27;]52;` rewrote the clipboard. `terminal_safe` (`src/common/TerminalText.cpp`) replaces every byte a terminal acts on — `ESC`, `BEL`, `CR`, the other C0, `DEL`, and the 8-bit CSI/OSC/DCS — with U+FFFD and keeps a tab, a newline and every byte of well-formed UTF-8, so an ordinary page's dump is byte for byte unchanged; it is applied to `--dump-dom` only, **not** to `--dump-dom-webplatform`, which is the html5lib corpus's data format — filtering that broke `plain-text-unsafe.dat` case #0, whose expected tree keeps a carriage return as two lines, and `make conformance` went 1973/1973 → 1972/1973; `make verify-page-text-terminal-safety` runs the real CLI over a page with an instruction in each of the four fields and passes 21/21, 17/21 with the dumps as they were, and pins the split (the corpus dump keeps its `\r`, the human one does not).**Phase 365** ([finding 365](docs/findings/365-cli-error-terminal-control.md)) sanitizes CLI file-open and navigation-error diagnostics, including a hostile HTTP response; the real-CLI verifier passes 8/8, up from 2/8, without changing paths or loader responses. **Phase 379** ([finding 379](docs/findings/379-css-paint-terminal-control.md)) filters CSS declaration names and values and paint text, and hardens `terminal_safe` against UTF-8 C1 controls and malformed sequences; its verifier passes 13/13, up from 6/13. **Phase 387** ([finding 387](docs/findings/387-console-terminal-control.md)) filters page-controlled console arguments and count labels in the interpreter and the independent VM while preserving script values, counter keys and program-owned ANSI decoration; the real CLI verifier passes 7/7, up from 2/7. Redirected console streams are filtered too. **Phase 402** ([finding 402](docs/findings/402-bytecode-terminal-control.md)) filters bytecode disassembly names and constants and both CLI compiler diagnostics without changing the compiled values; its real-CLI verifier passes 10/10, up from 3/10. **Phase 424** ([finding 424](docs/findings/424-cli-echo-terminal-control.md)) filters REPL results and CLI echoes of program name, render output paths and GUI initial page while keeping the values, actual paths, navigation and own ANSI unchanged; the real-process verifier passes 16/16, up from 7/16. **Phase 439** ([finding 439](docs/findings/439-layout-terminal-control.md)) filters element IDs and both text branches in human layout dumps without changing DOM or layout data; its real-CLI verifier passes 9/9, up from 6/9. **Phase 529** ([finding 529](docs/findings/529-xml-diagnostic-terminal-control.md)) filters document-controlled XML encoding-declaration text in both `--xml-canonical` and `--xml-events` CLI diagnostics via `terminal_safe`, without changing `XmlError`, parser behavior or canonical/event output; `make verify-xml-diagnostic-terminal-safety` captures the real CLI and passes 4/4 checks. **Still open:** ambiguous-width characters take one column (CJK ambiguous mode not modelled), and sequences needing the full UAX #29 class table are drawn as separate cells; the filter assumes a UTF-8 terminal, and tabs and newlines are retained, so log-line spoofing is not prevented; other direct terminal writes and terminal input/prompt echo, cell-origin rather than pixel clipping, rounded corners, shadow blur, and focus-ring marks being painted before later content can overwrite them | `src/render/TerminalRenderer.cpp`, `include/litebird/render/TerminalRenderer.hpp`, `src/render/TerminalWidthTables.cpp`, `tools/gen_terminal_width_tables.py`, `tools/conformance/verify_terminal_clipping.py`, `tools/conformance/terminal_clipping_fixture.cpp`, `tests/suites/598-terminal-flags-are-regional-indicator-pairs.cpp` | `docs/phases/183-terminal-ink-stays-in-the-viewport.md`, `docs/findings/187-terminal-ink-crossed-the-clip.md`, `docs/phases/368-the-pages-text-is-not-an-instruction.md`, `docs/findings/368-page-text-could-command-the-terminal.md`, `docs/phases/598-terminal-flags-are-regional-indicator-pairs.md`, `docs/findings/598-the-flag-was-two-narrow-letters.md` | Terminal cell checks are not a browser screenshot oracle; retain the two pre-existing rectangle/image controls and exercise the real HTML/display-list path |
| | | | |
| **GC leak audit & native-capture tracing** ([task](docs/tasks/gc-leak-audit-native-capture-tracing.md)) | | | |
| | | | |
| **HTTPS certificate test coverage remains partial.** ([task](docs/tasks/https-certificate-test-coverage-remains-partial.md)) | | | |
| | | | |
| **WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.** Phase 90 landed authenticated `wss://` TLS (OpenSSL 3 CA/SNI/DNS+IP SAN), Fetch `Origin` & mixed-content enforcement, relative URL resolution, live JS accessors, synchronous validation, CSPRNG keys/masks, RFC 6455/3629 framing/UTF-8 checks, `poll()` + wake-pipe I/O, and exit thread join; Phase 117 added upgrade cookies (`ws` matched as `http`, `wss` as `https`, `Set-Cookie` on `101` stored); Phase 161 (`docs/phases/161-websocket-binary-frames.md`, finding 166) landed binary frame exposure (`send(ArrayBuffer | TypedArray | DataView | Blob | File)`, live `binaryType` `"blob"`/`"arraybuffer"`, `new Blob([BufferSource])`). **Phase 169 (`docs/phases/169-websocket-permessage-deflate.md`, finding 174)** landed RFC 7692 `permessage-deflate`: zero-dependency streaming `Deflate::DeflateStream` / `Deflate::InflateStream` (`window_bits` 9..15 enforcement, context takeover & reset, stored-block fallback, decompression-bomb cap), `Sec-WebSocket-Extensions: permessage-deflate; client_max_window_bits` offer + fail-closed §7.1 validation reflected on `ws.extensions`, I/O-thread compression/decompression for text/binary/fragmented frames (`RSV1=1`, control frames `RSV1=0`), `1009` on >16 MiB bombs, `1002` on invalid `RSV1`/DEFLATE, and `1007` on post-inflate invalid UTF-8 (`make security-websocket`, 38/38 including 3 `wss://` Python `zlib` checks; `websocket_permessage_deflate_rfc7692`). **Phase 187** ([`docs/phases/187-websocket-message-and-close-events.md`](docs/phases/187-websocket-message-and-close-events.md), finding 191) gives `message` callbacks a real `MessageEvent` and `close` callbacks a `CloseEvent`, with trusted target/currentTarget state. The interface constructors already existed; WebSocket delivery had bypassed them and built plain objects. Worker message delivery and WebSocket `open`/`error` events were not changed by Phase 187. **Phase 205** ([`docs/phases/205-websocket-open-and-error-events.md`](docs/phases/205-websocket-open-and-error-events.md), finding 209) constructs trusted generic `Event` instances for WebSocket `open` and `error` callbacks, with target/currentTarget, AT_TARGET phase and a one-target composed path during dispatch; the existing `error.message` diagnostic expando is preserved. **Phase 242** ([`docs/phases/242-websocket-connect-tunneling.md`](docs/phases/242-websocket-connect-tunneling.md), finding 246) routes `wss://` through an HTTP CONNECT tunnel selected from `HTTPS_PROXY` / `https_proxy` (falling back to `ALL_PROXY` / `all_proxy`), honors host/domain/port `NO_PROXY` / `no_proxy` bypasses, and starts the existing target-host-verified TLS handshake only after a valid 2xx response; invalid proxy configuration and refusals such as 407 fail closed. **Phase 492** ([`docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`](docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md), [finding 492](docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md)) extends `CONNECT` tunneling to plain `ws://` via `HTTP_PROXY` / `http_proxy` (or `ALL_PROXY` / `all_proxy`, ignoring `HTTPS_PROXY`) and `NO_PROXY` / `no_proxy`, and adds a bounded 3-attempt Basic/Digest `407` retry loop (`stale=true`, `nextnonce`, credential/nonce erasure on refusal) shared via `ResourceLoader::resolve_proxy_connect_407` / `note_proxy_connect_success` (`make security-websocket`, 64/64; `tests/suites/492-http-websocket-proxy-routing.cpp`). **Still open:** `WebSocket.prototype` remains tracked in the host-constructor row above, and TLS directly to an `https://` proxy remains out of scope | `src/net/WebSocket.cpp`, `include/litebird/net/WebSocket.hpp`, `src/net/Deflate.cpp`, `include/litebird/net/Deflate.hpp`, `tools/security/verify_websocket.py`, `tests/suites/242-websocket-connect-tunneling.cpp`, `tests/suites/492-http-websocket-proxy-routing.cpp` | Phase 90 / finding 96 (`docs/phases/90-websocket-tls-fetch-policy-and-frames.md`, `docs/findings/96-websocket-tls-origin-and-framing.md`), Phase 117 / finding 122 (`docs/phases/117-cookies-on-the-websocket-upgrade.md`, `docs/findings/122-a-websocket-had-no-cookies.md`), Phase 161 / finding 166 (`docs/phases/161-websocket-binary-frames.md`, `docs/findings/166-websocket-discarded-binary-frame-type.md`), Phase 169 / finding 174 (`docs/phases/169-websocket-permessage-deflate.md`, `docs/findings/174-websocket-rejected-permessage-deflate.md`), Phase 187 / finding 191 (`docs/phases/187-websocket-message-and-close-events.md`, `docs/findings/191-websocket-events-were-plain-objects.md`), Phase 205 / finding 209 (`docs/phases/205-websocket-open-and-error-events.md`, `docs/findings/209-websocket-open-and-error-events-were-plain-objects.md`), Phase 242 / finding 246 (`docs/phases/242-websocket-connect-tunneling.md`, `docs/findings/246-websocket-could-not-use-a-proxy.md`), Phase 492 / finding 492 (`docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`, `docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md`) | Binary frames, `permessage-deflate`, typed `message`/`close`/`open`/`error` event delivery, and `ws://`/`wss://` HTTP CONNECT tunneling + proxy `407` auth are done; TLS directly to an `https://` proxy remains out of scope |
| | | | |
| **What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.** ([task](docs/tasks/what-is-left-of-dataview-and-typedarray-prototype-after.md)) | | | |
| | | | |
| **A built-in constructor refuses a call since Phase 396** ([task](docs/tasks/a-built-in-constructor-refuses-a-call-since-phase-396.md)) | | | |
| | | | |
| **A canvas has an origin-clean flag since Phase 237, and `drawImage` is what can taint it.** ([task](docs/tasks/a-canvas-has-an-origin-clean-flag-since-phase-237-and.md)) | | | |
| | | | |
| **The 2D context has `reset`, `isPointInStroke`, `createPattern` and `createConicGradient` since Phase 280** ([task](docs/tasks/the-2d-context-has-reset-ispointinstroke-createpattern-and.md)) | | | |
| | | | |
| **A `CanvasPattern` is a paint since Phase 370** ([task](docs/tasks/a-canvaspattern-is-a-paint-since-phase-370.md)) | | | |
| | | | |
| **Images are sampled bilinearly since Phase 382, and the two properties that choose it exist** ([task](docs/tasks/images-are-sampled-bilinearly-since-phase-382-and-the-two.md)) | | | |
| | | | |
| **Canvas `filter` exists since Phase 406** ([`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [finding 406](docs/findings/406-no-way-to-ask-for-a-filter.md)): `typeof ctx.filter` was **`undefined`**, so none of §4.12.5.1's ten filter functions could be asked for — while `ImageFilter` had six of them implemented in `src/render/ImageFilter.cpp` and nothing reaching it. One live accessor starting at `"none"`, a **whole-value** parser (an unknown function, a bad number, an unbalanced parenthesis or a `blur()` with no unit all leave the **previous** filter in place), the two missing matrices (`hue-rotate`, `saturate`) on one shared `apply_color_matrix`, and filtering done on the **captured buffer** rather than per pixel — a filter is a property of the drawing, not of a pixel, and `blur`/`drop-shadow` need their neighbours. **`replay_captured`'s coverage gate is right for a shadow and wrong for a filter:** a blur's softened edge and a drop shadow's silhouette are all at zero coverage, so the gate silently drew an *unfiltered* shape and every "is the shape the filtered colour" assertion passed. **`blur(2)` is invalid CSS** (`<length>` needs a unit; `blur(2px)` parses), and `drop-shadow`'s colour may come first or last with the blur optional. **Phase 535** replaces the box approximation in `ImageFilter::blur` with a normalized separable Gaussian (CSS length as σ, premultiplied alpha, transparent beyond the bitmap); filter `drop-shadow()` shares it. The 3σ support and σ cap at the largest bitmap dimension bound the work. **Phase 571** gives the value an environment, taken when the setter runs: the canvas element's computed `color` and font sizes through its document's stylesheets, falling back to the initial black and 16px when the element is not connected or there is no element. Drop-shadow's unstated colour is that `currentcolor` — the CSSWG's resolution of issue 2766, which §4.12.5.1.1 maps to the element colour at the time the colour is specified — and so is the `currentcolor` keyword itself; the colour is read by the full CSS `<color>` grammar via `Color::try_parse` (`rebeccapurple`, `hsl()`, `rgba()`, `transparent`, colour-first order), and `FilterFunction::color_is_currentcolor` records the resolution while save/restore carries the colour that went in. Lengths take `em`/`ex` against the element's font size, `rem` against the root's, and the absolute units `pt`/`pc`/`in`/`cm`/`mm`/`q`; percentages still have nothing to resolve against and stay invalid. **Still open:** `url()` filters — an SVG `<filter>` reference needs the document's filter elements and is refused. The Phase 406 50px radius cap was widened to the largest bitmap dimension, which remains the σ cap. | `src/render/Canvas2D.cpp`, `src/render/ImageFilter.cpp`, `tests/suites/406-canvas-filter.cpp`, `tests/suites/535-canvas-filter-gaussian-blur.cpp`, `tests/suites/571-the-shadow-colour-is-the-element-colour.cpp`, `tests/suites/571-currentcolor-is-the-colour-at-set-time.cpp`, `tests/suites/571-filter-lengths-take-em-ex-rem-pt.cpp`, `tests/suites/571-drop-shadow-reads-the-css-color-grammar.cpp`, `tests/suites/571-filter-ignores-what-it-still-cannot-parse.cpp`, `tests/suites/571-filter-colour-survives-save-and-restore.cpp` | [`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [`docs/findings/406-no-way-to-ask-for-a-filter.md`](docs/findings/406-no-way-to-ask-for-a-filter.md), [`docs/phases/535-canvas-filter-gaussian-blur.md`](docs/phases/535-canvas-filter-gaussian-blur.md), [`docs/findings/535-box-blur-was-not-gaussian.md`](docs/findings/535-box-blur-was-not-gaussian.md); HTML §4.12.5.1 | `fast_opaque` is gated on `m_capture_depth == 0`, so a filter bypasses it for free — but suite **391** aborts on that injection before this suite runs, so prove a fast-path catch by asking the canvas, not by the runner's exit status. `grayscale(0.5)` leaves the channels **unequal** (`155,27,27`, not `154,154,154`); the sigma=1 impulse in suite 535 is held to α 41 at centre, 25 axial and 15 diagonal; that suite also holds `drop_shadow` to the Gaussian weights without changing its source, and the 10×8 source in suite 406 answers 239 at its interior pixel under sigma=2 |
| | | | |
| **Canvas text styles exist since Phase 417** ([task](docs/tasks/canvas-text-styles-exist-since-phase-417.md)) | | | |
| | | | |
| **`Path2D` exists since Phase 426** ([task](docs/tasks/path2d-exists-since-phase-426.md)) | | | |
| | | | |
| **A `Path2D` preserves all four `roundRect` radii since Phase 443** ([task](docs/tasks/a-path2d-preserves-all-four-roundrect-radii-since-phase-443.md)) | | | |
| | | | |
| **`roundRect` preserves elliptical corner radii since Phase 454** ([task](docs/tasks/roundrect-preserves-elliptical-corner-radii-since-phase-454.md)) | | | |
| | | | |
| **`roundRect` rejects invalid radius lists before changing a path since Phase 466** ([task](docs/tasks/roundrect-rejects-invalid-radius-lists-before-changing-a.md)) | | | |
| | | | |
| **Canvas shadows exist since Phase 391** ([task](docs/tasks/canvas-shadows-exist-since-phase-391.md)) | | | |
| | | | |
| **AVIF, still: an AV1 intra-frame decoder.** The container is read since Phase 172 ([`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), finding 172): `AvifContainer` parses `ftyp`, `pitm`, `iloc`, `iinf`/`infe`, `iprp`/`ipco`/`ipma`, `ispe`, `pixi`, `av1C` and `colr`, bounds-checks every length and offset against its parent, and hands back the primary `av01` item's bytes, its size, its bit depths and its decoder configuration. 200,000 mutated files through it under ASan and UBSan: no crash. **Phase 218** ([`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md)) adds the CI-enforced differential oracle `make verify-avif` (`tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json`, `media_check --probe-avif`/`--decode-avif`/`--fuzz-batch avif`, also wired into `asan-verify`) with an independent ISO-BMFF + AV1 §5.3 OBU parser, 6 committed libheif-verified AVIF fixtures + 3 live libheif patterns, 8 hostile/malformed/unsupported refusals, 200 deterministic fuzz mutations, 5 negative controls, and an end-to-end `<img src="data:image/avif;base64,...">` `known_failure` reftest in `tests/render/reftests.json` — grading any future AV1 decoder pixel-by-pixel against libheif RGBA (`KNOWN` -> `FIXED` gate). What is still missing is the picture: there is no AV1 decoder, so `ImageDecoder::decode` returns `nullptr` for an AVIF and both the unit test and `verify-avif` / `reftests.json` assert that on purpose, so the day one lands they flip and say the row is done. AV1 is not VP8: `Vp8Decoder.cpp` is 1,451 lines and 583 of tables for a much smaller codec, so this is several sessions, not one. The AV1 specification's own §9.4 lists the default CDF tables normatively, which is where `Vp8Tables.cpp` took VP8's from RFC 6386 — take them from there, not from libaom. Alpha is a second `av01` item marked by an `auxl` reference (`iref`/`auxC`, not read here); a tiled image's primary is a `grid` item (refused, `Unsupported`); a sequence (`avis`) keeps frames in a track, not in `meta`; `irot`, `imir` and `clap` change presentation and are not read | `src/render/AvifContainer.cpp`, `include/litebird/render/AvifContainer.hpp`, `src/render/ImageDecoder.cpp`, `tools/media_check.cpp`, `tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json` | [`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), section 4; [`docs/findings/172-the-box-was-read-as-a-picture.md`](docs/findings/172-the-box-was-read-as-a-picture.md); [`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md); the AV1 specification §9.4 (default CDF tables), ISO/IEC 14496-12 (the box structure), ISO/IEC 23000-22 and the AV1 Image File Format specification | The row used to be one word, which read as one task and is several. The oracle (`make verify-avif`) is now in CI and ready to grade any AV1 intra-frame decoder pixel-by-pixel against libheif | `src/render/AvifContainer.cpp` (`Walk`) |
| | | | |
| **Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs, and WebGL 1/2 — measured by CI oracle since Phase 229** ([task](docs/tasks/audio-video-htmlmediaelement-mediasource-web-audio.md)) | | | |
| | | | |
| **The tree-walker's per-iteration cost is measured since Phase 204** (`docs/phases/204-the-tree-walker-pays-for-names-it-already-found.md`, finding 208): `make bench-js-core` (`tools/bench/bench_js_core.py`) runs seven scripts: a top-level global-var loop plus six local cases — a loop, a property loop, a call, recursion, an array and a method call. The local cases run **inside a function** (a top-level `var` is a property of `window` here, and measured 748 ms against 355 ms for the same loop in Phase 204), while the global case measures that path directly; **Node.js runs the global case with `-e`** so the `var` is global rather than CommonJS-local. Builds are alternated and medians reported, because every number on a two-vCPU host moves ±20% run to run. On `3a0b600`'s engine the tree-walker is **3× V8 on recursion and array indexing, 9× on a loop, 18× on a property loop and 27.5× on a call** — so `ROADMAP.md`'s "50–100× on loops and calls" was right about calls and wrong about loops, and that row now says this. Phase 204 took the counter: `eval_update` walks the scope chain **once** for `i++` and writes the binding it found, where it used to build a `Reference` (a `std::string` and a `JsValue` copy) and walk twice — **`loop` 1.11–1.13×, `property` 1.07–1.09×, `array` 1.01–1.10×, and `call`/`method`/`recursion` unchanged.** A per-scope cache of the last four bindings looked up was also built, proved correct, measured at **1.04×/1.00×/1.13× for 176 bytes of every scope, and reverted**; so was a global version stamp (bumped 3,000,078 times in a 1M-iteration loop, because a call defines three or four bindings) and a cached stack floor. **The scope chain is not where a loop's time goes in this engine** — the copies around a `Reference` were. **Phase 425 (PR #425, finding 425) corrected and optimized the next item:** a script-level `var` is an own global-object property here, not a scope binding followed by a second store. Before the fast path, `assign_identifier` missed `env->try_assign`, then `set_property` made `WindowExotic::set` and `assign_hook` repeat the failed binding lookup before one property store. Assignment now stores a writable own data property directly only when the global object is unfrozen; `eval_update` does likewise only for writable data properties with primitive values on an unfrozen global (object coercion can run user code). Accessors, read-only properties, frozen globals, `with`, and unresolved names stay on the general path. The 1.5M top-level loop moved **821.2 → 424.0 ms (1.94× faster)** vs the pre-change binary and **9.8× Node**; six local cases ranged **0.96–1.07×**, within the host's ±20% run noise. **Phase 455 (PR #455, finding 455) measured and optimized a narrow part of this frame cost:** for simple parameters without parameter expressions, `invoke_function` reserves a bounded estimate of 2–16 environment bindings before defining `this`, parameters, `var` names and hoisted functions. Two 31-run batches moved the `call` case **650.3 → 609.7 ms (1.07×)** and **644.1 → 604.8 ms (1.06×)**; Node measured 28.8 ms and 25.9 ms (21.2× and 23.4×). Its suite covers parameters, duplicate parameters, hoisted functions, `var` redeclaration, `arguments`, closures, defaults and arrows. **Still open:** `invoke_function` still allocates a `shared_ptr` environment, calls `define` for each binding, and constructs its `prepare` lambda and `EnvScope`; the Phase 204 profile's ~2.4 µs call-frame cost is not eliminated by this reserve; `JsValue::set_property`'s exotic branch compares origins through a `std::function` per write; `js_check_stack` recomputes the thread's stack floor per expression (~2% of the profile, caching it unproven); a `Binding` is 80 bytes, 32 of them an uninterned name | `src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`, `tools/bench/bench_js_core.py`, `Makefile`, `AGENTS.md`, `tests/suites/425-global-var-fast-path.cpp`, `tests/suites/455-function-call-environment-reserve.cpp` | `docs/phases/204-the-tree-walker-pays-for-names-it-already-found.md`, `docs/findings/208-the-evaluator-refound-the-name.md`, `docs/phases/425-global-var-fast-path.md`, `docs/findings/425-global-var-fast-path.md`, `docs/phases/455-function-call-frame-reserve.md`, `docs/findings/455-function-call-frame-growth.md` | The Phase 204 suite is `a_counter_is_written_where_the_walk_found_it` (postfix/prefix, a string counter, a property counter that is not the fast path, a shadow, an `eval` write — `1,2,`, as Node v22.22.3 prints — a global counter, the words of the `const`/TDZ refusals, per-iteration `let`, an undeclared name). Phase 425 adds `global_var_fast_path_preserves_global_object_semantics` (global assignments and updates, string and object coercion, accessors, read-only and frozen-global strict refusal, `with`, and local shadowing). Phase 455 adds `function_call_environment_reservation_preserves_bindings` (parameters, duplicate parameters, hoisted functions, `var` redeclaration, `arguments`, closures, defaults and arrows). The repeated call check is `python3 tools/bench/bench_js_core.py build/litebird --baseline <pre-change-binary> --only call --reps 31`; `make bench-js-core` runs all seven cases and `BENCH_JS_MAX_RATIO=` gates them. Other cases moved in both directions on this host, so Phase 455 claims only the repeated `call` result. The global-var path is fast-pathed by Phase 425; small-frame vector growth is optimized by Phase 455, while the remaining call setup and the bytecode VM are still open |
| | | | |
| **The bytecode VM has a differential oracle since Phase 259** (`docs/phases/259-the-vm-nothing-called.md`, finding 263): `ROADMAP.md` row 7 asks for the VM as the single engine with the tree-walker kept as a differential oracle, and **the oracle did not exist**. `grep -rn eval_bytecode tests/ tools/` was **empty** — no test, no tool, no caller — so the compiler was free to refuse `var` outright (`Function-scoped var is not supported by the bytecode compiler`), which it did, making **every ordinary script uncompilable**; 8 of 12 probe cases were refused and the 4 that worked had no declaration in them. A subsystem nothing calls cannot fail, so it does not. `make verify-bytecode` is new: `tools/conformance/bytecode_probe` runs one script through `eval` and `eval_bytecode` on the same document and `tools/conformance/verify_bytecode_agreement.py` requires the two answers to be equal, over **28 cases that must agree and 7 the compiler still refuses**, each named (destructuring, `switch`, `try`, `for...of`, `typeof` and the other unary operators, object spread, tagged templates). A case that starts agreeing while listed as refused **fails the run**, as the pixel oracle's `FIXED` does, so the list shrinks by decision and cannot quietly grow. It was **shown to fail** before it was trusted: with `+` compiling to `OpSubtract`, 11 disagreement lines appeared. The compiler learned `var` (**a binding of the function, not the block** — `var a = 1; { var b = 2; } a + b` is 3; a `let`-shaped stack slot answered 1, because leaving the block pops the slot), the ternary, `do`/`while`, `break` and `continue`: **28/28 agree, 395 suites**. Three defects found, all silent and two of them infinite loops: a block-nested `var` gave 1 instead of 3; `break` patched before `emit_loop` pointed *at* the back edge, so `while (true) { …; break; }` never ended; and a forward operand written at `at + 1` instead of `at` (because `emit_jump` answers the *operand* offset, not the opcode's) wrapped a jump to **65297**. **Still open:** making the VM *the engine* is much larger — it has no closures, `this`, `arguments`, exceptions or iterator protocol, which is why `require_simple_function` refuses so much; and **nothing was made faster** by this phase, which is the honest result. **Phase 273** ([`docs/phases/273-the-vm-says-what-type.md`](docs/phases/273-the-vm-says-what-type.md), [finding 277](docs/findings/277-the-vm-had-no-typeof.md)) then taught the compiler the one unary operator it refused: `typeof` compiles to `OpTypeOf`, which the VM answers with the tree-walker's own `js_typeof_value`, and an unresolvable operand answers `undefined` rather than throwing (`OpGetGlobal` pushes `undefined`). The case moved from REFUSES to AGREES — **33 agree, 6 refuse** — and `tests/suites/273-the-vm-says-what-type.cpp` holds it. **Phase 291** ([`docs/phases/291-the-vm-switches-on-a-discriminant.md`](docs/phases/291-the-vm-switches-on-a-discriminant.md), [finding 296](docs/findings/296-the-switch-went-to-an-interpreter.md)) then taught the compiler the one statement kind left on the list: `switch` compiles `ECMA-262 14.13.4` — the discriminant is evaluated once and kept on the stack, each clause test is a strict equality evaluated in source order until the first match, bodies fall through to the end, a plain `break` leaves the switch, and an unlabelled `continue` inside one reaches the enclosing loop (`Loop` gained an `is_switch` flag to tell the two apart). The clause scope is one block scope around the whole switch. The case moved from REFUSES to AGREES — **43 agree, 5 refuse** — and `tests/suites/291-the-vm-switches-on-a-discriminant.cpp` holds it. **Phase 384** ([`docs/phases/384-the-vm-spreads-an-object.md`](docs/phases/384-the-vm-spreads-an-object.md), [finding 384](docs/findings/384-the-object-literal-had-no-spread.md)) then taught the compiler the object-literal spread: the literal is built in source order on the stack — one empty object, `OpObjectDefine` for each `key: value`, `OpObjectSpread` for each spread — and the VM answers a spread with **the tree-walker's own `copy_data_properties`** (ECMA-262 §7.3.24), moved out of `JsEval.cpp`'s anonymous namespace so the VM links it; `JsOps.hpp` is #366's and was not touched. Computed keys, methods, accessors and `__proto__` remain refused, and the no-spread path is unchanged. The case moved from REFUSES to AGREES — **52 agree, 4 refuse** — and `tests/suites/384-the-vm-spreads-an-object.cpp` holds it. **Phase 397** ([`docs/phases/397-the-template-the-vm-never-called.md`](docs/phases/397-the-template-the-vm-never-called.md), [finding 397](docs/findings/397-the-template-the-vm-never-called.md)) then taught the compiler the tagged template: the tag evaluates first, the strings array is built fresh per evaluation with `raw` defined hidden (`OpDefineTemplateRaw`), the substitutions left to right, and `OpCall` carries the strings plus the substitutions — the same order `eval_tagged_template` runs. The case moved from REFUSES to AGREES — **59 agree, 3 refuse** — and `tests/suites/397-the-vm-calls-a-tagged-template.cpp` holds it. **Phase 421** ([phase](docs/phases/421-the-vm-binds-an-array.md), [finding](docs/findings/421-the-vm-refused-array-bindings.md)) compiles array binding declarations with a shared lazy iterator cursor, closes it on abrupt completion, and calls compiled iterator methods in the VM. The original refusal and 15 further cases now agree: **75 agree, 2 refuse**; `tests/suites/421-the-vm-binds-an-array.cpp` also checks iterator-close failure paths. Object patterns and destructuring assignments remain refused; `try`/`catch`, `for…of`, and general VM closure/receiver semantics remain open. **Phase 446** ([phase](docs/phases/446-the-vm-iterates-for-of.md), [finding](docs/findings/446-the-loop-the-vm-refused.md)) compiles simple `for…of` variable bindings and assignments using a lazy iterator step, closes on break/return/throw, and skips closing on a failing iterator step. The original case and 24 more move the oracle to **100 agree, 1 refuse**; `tests/suites/446-the-vm-iterates-for-of.cpp` also asserts cleanup and explicit refusals. `for…in`, `for await…of`, lexical and destructuring loop heads, and general closure semantics remain open. **Phase 456** ([phase](docs/phases/456-the-vm-catches-exceptions.md), [finding](docs/findings/456-the-try-the-vm-refused.md)) compiles ordinary try/catch with a simple or absent catch binding and unwinds frames, stack and iterators to its handler. The original last refusal and 18 witnesses agree: **119 agree, 5 refuse**; `finally`, catch patterns, jumps out of protected blocks or catch, and functions in catch remain explicit refusals. Nullish property reads originally did not throw; **Phase 474** ([phase](docs/phases/474-vm-nullish-property-reads.md), [finding](docs/findings/474-nullish-property-reads.md)) makes dotted and indexed VM reads raise a catchable `TypeError` for null or undefined. A computed key expression runs, but an object key is not coerced when its base is nullish, as Node requires. The original witness failed before the fix; 7 further cases bring the oracle to 143 agree, 8 refuse. **Phase 496** ([phase](docs/phases/496-nullish-computed-read-order.md), [finding](docs/findings/496-nullish-read-coerced-the-key.md)) fixes the tree-walker's early object-key conversion on nullish computed reads and method calls: the key expression runs first, then the base check, then conversion only for a non-nullish base. The original witness failed before the fix; three cases bring the combined oracle to **160 agree, 10 refuse**. **Phase 510** ([phase](docs/phases/510-nullish-computed-writes.md), [finding](docs/findings/510-nullish-reference-coerced-the-key.md)) removes the early object-key conversion for nullish computed assignments, updates and `delete`; simple assignment and destructuring still defer their TypeError until the value is ready. **Phase 530** ([phase](docs/phases/530-optional-delete.md), [finding](docs/findings/530-optional-delete-left-property.md)) makes optional `delete` preserve and delete its final property reference rather than read it; a short-circuited chain returns true without evaluating later keys. **Phase 586** fixes simple-assignment object-key conversion after the RHS. **Still open:** tree-walker compound/update object keys convert once instead of twice. **Phase 546** ([phase](docs/phases/546-vm-noncallable-calls.md), [finding](docs/findings/546-vm-noncallable-call-error.md)) makes `OpCall` throw a JavaScript TypeError without converting the non-callable value, after argument evaluation; eleven witnesses bring the oracle to **199 agree, 8 refuse**. **Phase 552** ([phase](docs/phases/552-vm-nullish-dotted-writes.md), [finding](docs/findings/552-vm-nullish-dotted-writes.md)) makes nullish dotted writes throw a JavaScript TypeError after the RHS and evaluates a simple dotted assignment base first; thirteen cases bring the oracle to **231 agree, 8 refuse** after Phase 540. **Phase 563** ([phase](docs/phases/563-vm-dotted-reference.md), [finding](docs/findings/563-vm-dotted-reference.md)) retains the original base for compound dotted writes and prefix/postfix updates; 22 witnesses bring the oracle to **275 agree, 8 refuse** after Phase 558. **Phase 578** ([phase](docs/phases/578-vm-update-numeric-conversion.md), [finding](docs/findings/578-vm-update-numeric-conversion.md)) converts update operands to numbers before arithmetic and before saving a postfix result; 28 witnesses bring the oracle to **340 agree, 6 refuse** after Phase 568. **Phase 588** ([phase](docs/phases/588-vm-computed-reference.md), [finding](docs/findings/588-vm-computed-reference.md)) retains the base and raw key for computed assignment/update references, preserving evaluation and per-access key conversion; 32 witnesses bring the oracle to **411 agree, 5 refuse** after Phase 582. **Phase 589** ([phase](docs/phases/589-computed-key-access.md), [finding](docs/findings/589-computed-key-access.md)) retains the tree-walker’s raw computed key through read and write, including logical assignment and computed `super`; six Phase 588 witnesses now agree, for **417 agree, 5 refuse**. **Still open:** BigInt, other VM arithmetic coercion, generic rather than source-named call diagnostics, and function-valued property reads being unconditionally bound (`e.constructor === TypeError` is false even though its prototype is correct). `tests/suites/456-the-vm-catches-exceptions.cpp` exercises nested catches and cleanup. **Phase 464** ([phase](docs/phases/464-the-vm-runs-finally.md), [finding](docs/findings/464-the-finalizer-the-vm-refused.md)) compiles finally on normal and throwing paths, preserving a pending throw unless the finalizer throws. The original finally refusal and 16 witnesses bring the oracle to **136 agree, 8 refuse**; return or jumps through finally and functions within it remain refused. `tests/suites/464-the-vm-runs-finally.cpp` checks nested finalizers, iterator cleanup and pending values. **Phase 479** ([phase](docs/phases/479-the-vm-returns-through-finally.md), [finding](docs/findings/479-the-return-that-skipped-finally.md)) compiles a return through one simple try/finally, retaining the result while the finalizer runs. The original case and 13 witnesses bring the oracle to **150 agree, 10 refuse**; nested handlers, loop/iterator unwinding, catch-and-finally and returns from a finalizer stay refused. `tests/suites/479-the-vm-returns-through-finally.cpp` checks scopes, throws and rooting; with Phase 474's seven cases the combined oracle has **157 agree, 10 refuse**. **Phase 504** ([phase](docs/phases/504-the-vm-returns-through-nested-finalizers.md), [finding](docs/findings/504-the-nested-finalizer-return.md)) unwinds returns through nested simple try/finally blocks, preserving the value and finalizer order. The original case plus 11 witnesses bring the oracle to **172 agree, 10 refuse**; intervening catch handlers, loops, switches and returns from finalizers remain refused. `tests/suites/504-the-vm-returns-through-nested-finalizers.cpp` checks scopes, throws, GC and ordering. **Phase 524** ([phase](docs/phases/524-the-vm-returns-through-catch-and-finally.md), [finding](docs/findings/524-the-return-across-catch.md)) tracks catch and finally handlers in runtime order and removes them inside out on return, preserving outer handlers for finalizer throws. Three protected-return refusals and 14 witnesses bring the oracle to **188 agree, 8 refuse**. Returns from catch through an active finalizer, returns from finalizers, and loop/iterator unwinding remain refused; `tests/suites/524-the-vm-returns-through-catch-and-finally.cpp` covers exceptions, scopes, GC and callbacks. **Phase 540** ([phase](docs/phases/540-the-vm-returns-from-catch-through-finally.md), [finding](docs/findings/540-the-catch-return-behind-finally.md)) extends that ordered unwind to returns from catch bodies. The original refusal and 18 witnesses bring the oracle to **218 agree, 8 refuse**; finalizer returns and loop/iterator unwinding remain refused. `tests/suites/540-the-vm-returns-from-catch-through-finally.cpp` checks nested scope, throw precedence, GC and callbacks. **Phase 558** ([phase](docs/phases/558-the-vm-returns-through-finalizers-and-outer-loops.md), [finding](docs/findings/558-the-finalizer-and-iterator-return.md)) handles returns when every active handler is inside all loops: finalizers run before the enclosing for-of cursors close inside out. Two refusals and 20 witnesses bring the oracle to **253 agree, 8 refuse**; interleaved handlers/loops and returns from finalizers remain refused. `tests/suites/558-the-vm-returns-through-finalizers-and-outer-loops.cpp` checks ordering, throw precedence, nested cursors, GC and callbacks. **Phase 568** ([phase](docs/phases/568-return-through-interleaved-loops.md), [finding](docs/findings/568-interleaved-return-cleanup.md)) interleaves returns through handlers and loops, closing each cursor before leaving its enclosing handler. Two refusals and 35 witnesses bring the oracle to **312 agree, 6 refuse**; returns from finalizers and jumps across handlers remain refused. `tests/suites/568-return-through-interleaved-loops.cpp` checks order, error precedence, GC and callbacks. **Phase 582** ([phase](docs/phases/582-return-from-a-finalizer.md), [finding](docs/findings/582-finalizer-return-completion.md)) permits a finalizer return to replace a pending normal, return or throw completion, then unwinds the remaining enclosing handlers and iterators. The refusal and 38 witnesses bring the oracle to **379 agree, 5 refuse**; jumps through handlers and closures in catch/finally remain refused. `tests/suites/582-return-from-a-finalizer.cpp` checks completion precedence, scopes, iterators, GC and callbacks. **Phase 592** ([phase](docs/phases/592-finalizer-break.md), [finding](docs/findings/592-finalizer-break.md)) permits guarded break/continue from a finalizer to a while loop without crossing a live handler; one refusal and 24 witnesses bring the oracle to **442 agree, 9 refuse**, with five new guarded refusals. Script `while(true){try{1}finally{break}}` produces `1` in the tree-walker but `undefined` in Node; it remains refused until script completion is corrected. Inlined return-finalizer jumps, jumps across handlers or from catch, jumps with active switches and other target forms remain refused. `tests/suites/592-finalizer-break.cpp` checks completion, locals, handlers, GC and iterators. **Phase 601** ([phase](docs/phases/601-inlined-finalizer-jumps.md), [finding](docs/findings/601-inlined-finalizer-jumps.md)) permits guarded while jumps from one inlined return finalizer by carrying surviving loop fixups through the saved-context restore. The hidden pending return is removed when replaced, and retained for loops inside the finalizer. One refusal and 22 witnesses bring the oracle to **465 agree, 10 refuse**, with two new guards for nested inlining and switches pruned during the unwind. Jumps across handlers, from catch, involving active or pruned switches, to other loop forms, and ambiguous script completion remain refused. `tests/suites/601-inlined-finalizer-jumps.cpp` checks multiple returns, locals, handlers, iterators and GC. **Phase 613** ([phase](docs/phases/613-bytecode-catch-array-binding.md), [finding](docs/findings/613-bytecode-catch-array-binding.md)) compiles catch array bindings without defaults using the existing iterator and lexical-scope cleanup. One refusal and 27 witnesses bring the oracle to **493 agree, 17 refuse**, with eight new guards for defaults, object patterns, direct eval, duplicate names and declarations shadowing active catch-array names. Defaults, object catch patterns, direct eval, such shadowing declarations, closures and jumps from catch remain refused; general VM closure and TDZ semantics remain incomplete. `tests/suites/613-bytecode-catch-array-binding.cpp` checks scopes, finalizers, iterators and GC. **Phase 622** ([phase](docs/phases/622-catch-array-shadowing.md), [finding](docs/findings/622-catch-array-shadowing.md)) admits a single `let` shadow of an array catch binding as the first statement of a deeper block, with a literal or no initializer and no active or pruned switch. It records catch-body depths and the first direct declaration; other TDZ-sensitive cases stay refused. One refusal and 20 witnesses bring the oracle to **514 agree, 26 refuse**, with ten new guards for TDZ, const, declarations and switch stack safety. `tests/suites/622-catch-array-shadowing.cpp` checks nested scopes, handlers, loops, returns and GC. **Phase 623** ([phase](docs/phases/623-bytecode-catch-jumps.md), [finding](docs/findings/623-bytecode-catch-jumps.md)) permits `break` and `continue` in or out of `catch` across loops and lexical-free switches when no live handler, switch case lexical, or unsafe script completion is crossed, and fixes `ForStmt`/`DoWhileStmt` `break` condition pops and loop/switch local cleanup. One refusal and 19 witnesses bring the oracle to **534 agree, 30 refuse**, with five new guards for live handlers, switch case lexicals, and script completion; live-handler jumps, switch case lexicals, labelled jumps, closures in `catch`/`finally`, and script expression completions remain refused. `tests/suites/623-bytecode-catch-jumps.cpp` covers loop/switch targets, locals, array catch bindings, iterator close/error unwinding, nested handlers, and GC. **Phase 634** ([phase](docs/phases/634-catch-destructuring-shadow.md), [finding](docs/findings/634-catch-destructuring-shadow.md)) allows a first-statement nested single-name array `let` shadow of an array catch binding, with a literal-only array source of at most 255 elements and no active or pruned switch; iterator binding and scope cleanup remain in use. One refusal and 24 witnesses bring the oracle to **559 agree, 40 refuse**, with eleven new guards for TDZ, patterns, declarations and switches. Other destructuring, TDZ, const and general closures remain open. `tests/suites/634-catch-destructuring-shadow.cpp` checks iterators, catch jumps, GC and the byte-sized array count boundary.| `src/js/BytecodeCompiler.cpp`, `include/litebird/js/BytecodeCompiler.hpp`, `tools/conformance/bytecode_probe.cpp`, `tools/conformance/verify_bytecode_agreement.py`, `tests/suites/259-bytecode-agrees-with-the-tree-walker.cpp`, `Makefile`, `src/js/VM.cpp`, `include/litebird/js/OpCode.hpp`, `tests/suites/273-the-vm-says-what-type.cpp`, `tests/suites/291-the-vm-switches-on-a-discriminant.cpp`, `tests/suites/384-the-vm-spreads-an-object.cpp`, `tests/suites/397-the-vm-calls-a-tagged-template.cpp` | `docs/phases/259-the-vm-nothing-called.md`, `docs/findings/263-the-vm-was-never-called.md`, [Phase 273](docs/phases/273-the-vm-says-what-type.md), [finding 277](docs/findings/277-the-vm-had-no-typeof.md), [Phase 291](docs/phases/291-the-vm-switches-on-a-discriminant.md), [finding 296](docs/findings/296-the-switch-went-to-an-interpreter.md), [Phase 384](docs/phases/384-the-vm-spreads-an-object.md), [finding 384](docs/findings/384-the-object-literal-had-no-spread.md), [Phase 397](docs/phases/397-the-template-the-vm-never-called.md), [finding 397](docs/findings/397-the-template-the-vm-never-called.md) | The check is `make verify-bytecode`, and `--dump` prints every answer, which is how a case moves from the refused list to the agreeing one. Take the next statement kind from that list, and add its case to `REFUSES` first so the day it works is a failure that says so |
| | | | |
| **`::before` and `::after` generate since Phase 215** ([task](docs/tasks/before-and-after-generate-since-phase-215.md)) | | | |
| | | | |
| **The geometry a script reads disagrees with the painted layout.** ([task](docs/tasks/the-geometry-a-script-reads-disagrees-with-the-painted.md)) | | | |
| | | | |
| ~~**`import(...)` does not parse.**~~ **Done in Phase 224 ([`docs/phases/224-import-is-a-call-where-a-paren-follows.md`](docs/phases/224-import-is-a-call-where-a-paren-follows.md), finding 228).** `await import('./specLinks.mjs')` in APG `shared/js/app.js` (line 52) throws `SyntaxError: Unexpected token 'import'` (the token is reached in expression position and `fail_unexpected` throws at `JsParser.cpp`), so the spec-link enhancement in app.js dies; the tabs widget survives (`tabs-automatic.js` is a classic script). ECMA-262 §13.3.12 makes `import(specifier)` an expression: the statement path now lets `import` through when `(` follows it (`import.meta` and `import x from` are still refused, with their own messages), `parse_primary` parses the argument into an `ImportCallExpr`, and `parse_new` refuses `new import(x)` while `new (import(x))` parses and is a run-time `TypeError`, as in Node v22.22.3. Evaluating it runs ToString on the specifier at the call site — a `Symbol` throws rather than rejecting — and answers a rejected promise whose `TypeError` names the specifier, because no module loader exists. **What is still open:** the evaluation half, in the sense this row meant it — nothing is loaded, so an imported binding is never there and `import()` always rejects; a second argument is a `SyntaxError` here where Node rejects with *The second argument to import() must be an object*; and `import.meta` stays refused | `src/js/JsParser.cpp`, `include/litebird/js/JsParser.hpp` (`ImportCallExpr`), `src/js/JsEval.cpp` (`NodeKind::ImportCall`) | ROADMAP tier 2 row on ES-module semantics; holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`) · Phase 224 | The parse half, as this row asked: the acceptance is that `import('./x.mjs')` parses and answers a rejected promise, and the ES-module row owns the loader. Strictly additive over the classic-script path: `import.meta`, `import x from` and a bare `typeof import` are refused exactly as before
| | | | |
| **`<dialog>` gets its UA box and centring since Phase 223** (`docs/phases/223-the-dialog-that-was-never-given-a-box.md`, finding 227): the UA sheet now carries HTML §Rendering 15.3.3's own dialog rule — `border: solid` (3px), `padding: 1em`, a background, and `width`/`height: fit-content` with `margin: auto` — and `:modal`, a real pseudo-class answered from the document's modal-dialog pointer, switches it to `position: fixed` with both block insets, so an open `showModal()` dialog is centred on both axes over the backdrop the painter already drew. Measured on the row's own oracle (holdout-01 H3's open frame): border 0px→3px solid black, padding 0px→16px, background transparent→white, placement in-flow top-left→fixed centred; the page behind it was already `(229,229,229)` and still is. Getting there needed three shorthands repaired (`border: solid` emitted no width, `inset` was accepted and dropped, out-of-flow auto margins were never solved). **Phase 281** ([`docs/phases/281-fit-content-uses-max-content.md`](docs/phases/281-fit-content-uses-max-content.md), finding 286) fixes the missing max-content measurement: `width: fit-content` and CSS 2.1 shrink-to-fit now use `min(max-content, max(min-content, available))`, with text measured by the active font. On the byte-identical H3 open-frame oracle, the dialog is now 166.6×94px (border box; CSS width 128.6px), and the full-frame RGBA mismatch fell from 36,424 to 24,300 of 480,000 pixels. The remaining width gap includes the native `<select>`, which still has zero intrinsic width and no painted control. **Phase 389** ([`docs/phases/389-modal-dialog-overflow-clips-content.md`](docs/phases/389-modal-dialog-overflow-clips-content.md), finding 389) adds HTML §Rendering 15.3.3's `overflow: auto` to `dialog:modal`. `paint_atom` emits chrome before the padding-box clip, so the dialog border and background stay visible while overflowing contents are clipped; scrollbar painting and scroll offsets remain unimplemented. **Still open:** `::backdrop` is not author-addressable (the colour lives in the painter); the native `<select>` still paints nothing | `src/css/StyleResolver.cpp` (UA sheet + shorthands), `src/dom/Selector.cpp`, `src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`, `include/litebird/layout/LayoutBox.hpp`, `include/litebird/css/StyleResolver.hpp`, `tests/suites/281-fit-content-uses-max-content.cpp` | holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`); [Phase 281](docs/phases/281-fit-content-uses-max-content.md) / [finding 286](docs/findings/286-fit-content-used-min-content.md); HTML §Rendering 15.3.3; `oracle-frames/H3-ref-open.png` | Phase 281's sizing fix is measured in the same H3 frame: CSS width 128.6px, border box 166.6×94px versus Chromium's 255.7px CSS width and 293.7×111px border box; RGBA mismatch 36,424 → 24,300 pixels. The remaining width gap is the unpainted, zero-width native `<select>`; Phase 389 uses the existing padding-box clip after chrome, with scrollbar painting and scrolling still out of scope |
| | | | |
| ~~**`with` statements are a parse error.**~~ **Done in Phase 246 ([`docs/phases/246-with-statement.md`](docs/phases/246-with-statement.md), finding 250):** sloppy-mode `with (expr) stmt` now parses (`WithStmt`) and executes through Object Environment Records (`JsEnvironment::make_with_scope`, ECMA-262 §14.11 / §9.1.1.2) while strict mode continues to reject `with` early (top-level `"use strict"`, strict functions, `new Function`, strict direct `eval`, and class bodies/static blocks) and single-statement lexical/class/function declarations are rejected. `with_object_has_binding` checks `HasProperty(O, N)` before consulting `O[@@unscopables]`, exercising Phase 233's 16-name `Array.prototype[Symbol.unscopables]` table ([finding 237](docs/findings/237-there-was-no-unscopables-table.md)) so outer bindings win over unscopable array methods; `eval_call`/`eval_tagged_template` pass `WithBaseObject()` as `this`; `eval_assign`/`exec_var_decl`/`bind_pattern`/`eval_update`/`typeof`/`delete`/completions/generators/`async`/`await` and GC root/cycle tracing all support `with` scopes with zero overhead outside `with` (`has_with_ancestor()`). Oracle: `python3 tools/conformance/verify_with_statement.py` (CI-wired, **19/19** match Node.js v22.22.3 including TodoMVC's runtime-compiled template pattern) and `tests/suites/246-with-statement.cpp` | `include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`, `include/litebird/js/JsInterpreter.hpp`, `src/js/JsInterpreter.cpp`, `src/js/JsEval.cpp`, `src/js/BuiltinsArray.cpp`, `src/js/BuiltinsObject.cpp` | ECMA-262 §14.11, §9.1.1.2, §23.1.3.34; [`docs/phases/246-with-statement.md`](docs/phases/246-with-statement.md); [`docs/findings/250-with-statement-and-object-environment-records.md`](docs/findings/250-with-statement-and-object-environment-records.md) | Closed. Note: ES2024 / Node.js v22.22.3 do not define a separate `%TypedArray%.prototype[@@unscopables]` property (`undefined` on `%TypedArray%.prototype`) |
| | | | |
| ~~**`ResourceLoader::resolve_url` drops the base document's last path segment for query-only references.**~~ **Fixed in Phase 221** ([finding 225](docs/findings/225-query-references-lost-the-filename.md)): query-only, fragment-only and empty references preserve the base path; absolute URL bases use the URL parser and relative filesystem-style bases keep their path. A direct Node URL differential agrees on 50/50 pathless cases (1/50 before), and holdout-02 H4's real link click now navigates and fills the sorted, decoded parameter table. **Phase 231** ([finding 235](docs/findings/235-relative-path-resolution-was-string-splitting.md)) resolves path-bearing references against absolute hierarchical URLs with the URL parser: 132/132 agree with Node, up from 22/132; dot segments cannot turn the host into a path segment. **Still open:** legacy relative filesystem-style and opaque bases, absolute-reference passthrough and full anchor same-document navigation. | `src/net/ResourceLoader.cpp`, `tests/suites/221-pathless-references-keep-the-document.cpp`, `tests/suites/231-path-bearing-url-references.cpp`, `tools/conformance/verify_relative_navigation.py`, `tools/conformance/verify_path_resolution.py` | `docs/phases/221-query-references-keep-the-document.md`, `docs/findings/225-query-references-lost-the-filename.md` | H4 is a now-exposed regression check, not a fresh compatibility score |
| | | | |
| ~~**Tab advances a ring index without ever calling `focus()`.**~~ **Done in Phase 228 ([`docs/phases/228-the-tab-key-moves-the-focus.md`](docs/phases/228-the-tab-key-moves-the-focus.md), finding 232).** `focus_next()`/`focus_prev()`/`focus_element()` (`src/shell/BrowserShell.cpp`) increment `m_focused_index` over `m_interactive_elements` and only set `m_dirty` — no `focus()`, no `blur()`, no dispatched events. Measured (holdout-02 H2): after clicking `#number1`, typing and two Tab presses, `document.activeElement` is still that input. They now move the document's focus through the bindings' own `dom::focus_element` — the path `element.focus()` uses — so `document.activeElement` follows the ring and `blur`/`focusout`/`focus`/`focusin` reach the page's listeners and `:focus` matches; the index became only where the walk stands between presses, reconciled with `document.focused_element()` first, so a script's own `el.focus()`, a removed stop or an inert one sets where the next Tab starts. Measured on the same page: `BODY` before the first Tab, `#number1`/`#number2`/`#go` after the first three, the page's log in step. ~~the ring's stops are not `is_focusable` — `tabindex` elements, `select`, `textarea`, `contenteditable` and `summary` are reachable by `focus()` but not by Tab~~ **Fixed in Phase 409** ([`docs/phases/409-tab-reaches-every-focusable.md`](docs/phases/409-tab-reaches-every-focusable.md), [finding 409](docs/findings/409-the-ring-was-not-the-tab-order.md)): `scan_interactive_elements` asked three tag names and a `btn` heuristic instead of the bindings' own `is_focusable`, so the ring and `focus()` disagreed about what a stop was — and Phase 228's own suite asserted the defect as the contract ("that div is not a ring stop"), which is why it survived. The scan asks `is_focusable` now, in tree order; the three clickable-but-not-focusable kinds (a `btn`-classed `div`, a `btn`-ish id, any element with a click listener) are collected in a second pass and appended, so the ring only grows at its end and no page loses a stop. Clicks never used the list (`element_at` hit-tests the layout), so pointer behaviour is untouched. `tests/suites/409-tab-reaches-every-focusable.cpp` needs the ring and `focus()` to give one answer across eight focusable kinds and three that must stay out, and walks all eight with Tab; on `main`'s `BrowserShell.cpp` it fails at the first assertion. 464/464 suites, js-conformance 1152/1158 and dom-conformance 678/678 unchanged. **Phase 461** ([phase](docs/phases/461-positive-tabindex-order.md), [finding](docs/findings/461-tab-order-ignored-positive-tabindex.md)) sorts positive `tabindex` stops numerically before zero/default stops, stably in tree order for ties; the legacy candidates are still appended. **Phase 473** ([phase](docs/phases/473-negative-tabindex.md), [finding](docs/findings/473-negative-tabindex-was-a-tab-stop.md)) skips negative `tabindex` in both Tab directions while retaining those entries as anchors for programmatic focus, and reads sign changes at the keypress. **Phase 511** ([phase](docs/phases/511-focus-skips-unfocusable.md), [finding](docs/findings/511-tab-stalled-on-a-nonfocusable-candidate.md)) skips candidates rejected by the DOM focusability or modal-inertness checks, without removing legacy click targets from the list. **Still open in this area:** priority and candidate-list changes need a layout rebuild, the DOM focusability predicate lacks some visibility and shadow-tree rules, and full sequential focus navigation is not implemented; the `change` event the H2 gate fails on is not fired by the blur path (the control's value is unchanged by a focus move, so `change` is a listener's to see only where the platform would fire it); a click does not move the index; and Shift+Tab is the terminal's own escape sequence, not a key `handle_key` carries | `src/shell/BrowserShell.cpp` (`set_document_focus`, `forget_focus_if_gone`, `scan_interactive_elements` and the focus ring), `include/litebird/shell/BrowserShell.hpp` | holdout-02 (`tools/real_pages/holdout-02/README.md`) · Phase 228 | Fix must dispatch, not just move a number — the H2 gate fails precisely at the missing `change`. Phase 409 moved this suite's own `sink` assertions: it had asserted the defect (the `tabindex` div is not a stop), and a suite that states the bug as the contract is how the bug survived |
| | | | |
| **Adjacent Latin composition asks the font (Phase 234, finding 238).** ([task](docs/tasks/adjacent-latin-composition-asks-the-font-phase-234-finding.md)) | | | |
| | | | |
| **Missing Latin composites use covered canonical parts (Phase 240, finding 244).** ([task](docs/tasks/missing-latin-composites-use-covered-canonical-parts-phase.md)) | | | |
| | | | |
| **An inline-block sits on the line since Phase 274** ([task](docs/tasks/an-inline-block-sits-on-the-line-since-phase-274.md)) | | | |
| | | | |
| **An array's non-writable `length` was written through, since Phase 428** ([task](docs/tasks/an-arrays-non-writable-length-was-written-through-since.md)) | | | |
| | | | |
| **Four `Object.prototype` methods (`hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`) refused `null`/`undefined` receivers, since Phase 445** ([task](docs/tasks/four-object-prototype-methods-hasownproperty-isprototypeof.md)) | | | |
| | | | |
| **The wrapper prototypes carry their internal slots since Phase 638** ([task](docs/tasks/638-the-wrapper-prototypes-carry-their-internal-slots.md)) | | | |
| | | | |