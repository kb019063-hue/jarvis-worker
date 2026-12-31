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

**Each rule here is the rule and no more.** Until 30 November 2026 this file
also told what brought each rule about: 121 KB, which every agent read
before every task. All of that is in `docs/rules/`, word for word, one file
for each section here, and each section names its file under its heading.
Read it when a rule is unclear, seems wrong, or before you change it. A
passage a tool or note names that you do not find here is in `docs/rules/`
(`grep -rn 'Merged 59' docs/rules/`). **A new rule is written here in a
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

**Only a landing session merges, watch or no watch.** In its watch it takes
every pull request that is finished, without being asked, tries each in the
browser, tests those that lose nothing together with `main` in one CI run (a
*lot*), and merges each as it is: `main` only ever gets a tree that a whole
run passed on. With no watch on, a finished one waits for the next.

1. **Take a name.** One made-up word, yours for as long as your chat lasts.
   Not a model's name: two agents can be the same model. See that it is free
   (`gh pr list --state all --search '"Agent: Heron" in:body'` finds
   nothing), and then:
   - `Agent: Heron` is the fourth line of every pull request you open, under
     the three of "Before starting";
   - **your name is the first word of every reply to the person**, every
     time: the person has many chats, and finds yours by it.
   A name in `tools/ci/retired.txt` is the name of a chat the person has
   retired. It is never free again, and a pull request under it is not
   taken and not merged: `check_pr.py claim N` says NO to it. If it says
   that to you, stop, and tell the person so first thing in your reply.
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
3. **When your pull request is finished, a watch lands it: nobody merges
   their own since 10 December 2026.** GitHub refuses `gh pr merge`
   ("the base branch policy prohibits the merge"): since 03:20 UTC that
   day the rule on `main` asks for the status `Lands through a watch`,
   which only a watch gets for a head (`tools/ci/gate.py`).
   Finished is: the checks of "What "done" means" pass, `WIP:` is off the
   title, the pull request is no draft any more (`gh pr ready N`), and CI is
   green on the head commit (wait for it with `gh pr checks N`, once a
   minute; not with `gh run watch`). Then run
   `python3 tools/ci/check_pr.py merge N` and do what its last lines say.
   **Take `WIP:` off, and `gh pr ready N`, with your last push, and not
   before**: while a watch is on, the pull request can be taken from that
   moment, as it is. **Read #N's comments again before every push**: the take
   can arrive while you work, and a moved head leaves its lot (#1555, 29 December).
   - **`do not merge: …`** #N is taken as it is, by the watch that is on
     or by the next. Push nothing more to it, not an empty commit "to start
     CI" either, and do not merge `main` into it, however far `main` has
     moved. **If you find a fault in it after that, take it back before you
     push**: `gh pr ready N --undo`, and `WIP:` in front of its title
     again. Wait with `python3 tools/ci/check_pr.py landed N`, which looks
     for up to four minutes and says one of five things, each with
     what to do about it: `docs/rules/working-together.md` has them
     (the same five, at length).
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
     are that, and nothing to mend.** Every job of CI runs before the merge,
     on the lot.
     You still run the checks of "What "done" means" here before the last
     push: a pull request that fails a job in the lot takes the others in it
     back a run;
   - a finished pull request is taken while its own run is still going, and
     lands when that run and the lot's have both passed. One that is a draft
     again, or has `WIP:` back, is out of its lot;
   - **what the landing session cannot land goes back**, with one line on
     the board and the same in #N:
     `Lander: #N is yours again (head abc1234): why`. #N is then left alone
     until its head is another commit. **One that GitHub would still merge
     as it is becomes a draft with that line** (it went back for what it
     does, not for a conflict): mend it, push, and `gh pr ready N` with
     that push;
   - **one that breaks something `main` has right goes back, whatever
     else it mends** (the person, 8 December). The trial runs a page in
     the reference browser, on `main` and with yours
     (`tools/watch/try.sh`: run it before you call yours finished); a
     case `main` has as the browser has it and yours has not is lost,
     and the line that sends it back names it. **Since 14 December one
     kind of loss lands, with a row the landing session writes: a fault
     `main` already has by another door, which yours only shows.** A
     control page measures that; add no code that hides such a case
     (`docs/rules/landing.md`; there too: where the standard leads).
     **A row is never for what yours itself breaks.** One you
     merged yourself that made `main` worse still gets
     `Lander: #N made main worse in one thing: …`: **answer it in #N**;
   - **what the landing session writes of your pull requests is counted**
     (`python3 tools/watch/record.py`, which the person reads): each time
     one went back, each `made main worse in one thing`, and
     `Lander: #N was merged against a rule: …`, which is a merge while a
     watch was on or on the short run. Your answer in #N stands under it;
   - the landing session pushes nothing to anybody's branch, and closes no
     pull request but on the person's word. A finished pull request whose
     agent is gone, and whose conflict needs no judgement (the suite count,
     a row of the table), is **carried**: resolved in the landing session's
     own branch, and said in #N. A conflict in code is never the landing
     session's;
   - **nobody but the landing session's tool writes the status comment of
     the board**: `check_pr.py watch --beat` and `--off` refuse everybody
     else.
   - **the landing sessions are Junco, senior since 29 December 2026
     (the person's word that day), and a second lander under Junco's
     supervision, named by the person; the second lander lands and
     changes nothing, as Junco did from 8 December 2026.** `NAME: #N is
     yours again (head abc1234): why` sends yours back in either name.
     One watch holds `main` at a time, the one the status comment
     names. What needs a judgement (a rule, a tool, a row, whether the
     browser is the one that deviates, `made main worse`) the second
     lander puts to Junco (`NAME: for Junco: #N …`) and #N waits, and
     Junco puts such a thing to the person; Junco supervises the
     second lander.
     `docs/rules/landing.md` is how a watch is run.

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
   slow machine is not a broken `main`: do nothing. Nor is a job that passed
   on the same tree before the merge: the line then says "`main` is not
   broken" and names that run. Go on as usual, and write the test the report
   names on the board, unless a line there has it: the landing session mends
   it. When the line says that every run since has failed in that job too,
   something outside the tree has changed (a date, a download): nothing can
   be merged, and you say it first in your reply. A merge that should not
   have happened is a broken `main`. Then:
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
   person you work for. One it marks `IT LOOKS WHOLE` has its phase, finding
   and suite pushed and a green run: its agent's last step may be all it
   lacks. Say that to the person, whose Continue in that chat may land it.
   **When the person tells you that an agent is retired and its task is
   yours**, three things, in this order. Say so in a comment on its pull
   request, your name first, with the number of your own. Take what it
   holds: `git fetch origin "+refs/pull/N/head:refs/remotes/origin/prN"`,
   then `git cherry-pick` its commits or read them. Then close it: `gh pr
   close N --comment "NAME: closed on the person's word, its agent is
   retired; the task goes on in #M"`. It is the one pull request an agent
   closes that is not its own, and only on the person's word.
   A fourth, since 3 December 2026: add its name to `tools/ci/retired.txt`
   in your own pull request, one line: the name, the day, what was open.
2. **Claim before doing the work.** **First bring your checkout up to
   `main`** (`git fetch origin && git merge origin/main`): a sandbox keeps
   the `main` of the minute it was made, and a task that its table calls
   open can be done on `main`. Then pick a task that nobody has
   (`python3 tools/tasks.py`, which says how far behind `main` the checkout
   is and marks such a row `DONE ON MAIN`), push a first commit (an empty
   one will do, with `[skip ci]` in its message) and open a pull request
   **as a draft** (`gh pr create --draft`; `gh pr ready N --undo` makes an
   open one a draft), whose title begins with `WIP:` and whose text begins:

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
   file under it, so **name the files, and a directory only when it is new
   and yours**. A change that is not engine work (documents, tooling, CI)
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
   be changed by both, **and of each earlier pull request that changes one
   of yours it gives the task, in that claim's words: read it**, for two
   `Task:` lines can word one piece of work differently. **When an earlier
   claim has the same task, read that claim before anything else**: a piece
   of work is done once, and the later claim takes another piece of the
   task, or another task, under the number it has. The landing session does
   not take the later of two pull requests for one piece of work while the
   earlier one is at work. `claim N` and `merge N` refuse a pull request
   whose task is done on `main`. **`claim N` prints first what others have
   written on #N since your last word there, and `merge N` prints it last:
   read it, and answer in a comment**, your name first. A comment on your
   pull request is the only way the landing session reaches you.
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
2. **When yours went back for a conflict, merge `main` into your branch.**
   Resolve, run the checks again, push, and let CI pass on that commit. A
   merge that compiles is not yet a merge that is right: your suite says.
   A finished one is left as it is: a `main` that has moved is the landing
   session's.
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
   - **a row whose work is in the tree and which no open pull request holds
     may be struck by a pull request that takes no phase and no finding of its
     own**, when the strike is the only change to that row: its title in `~~`,
     then `**Done in Phases N**` naming the phase or phases that landed it,
     with links to their write-ups. `check_pr.py claim N` and `merge N` take
     no other change to another task's row, and a phase `main` has no
     write-up for is no strike at all;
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

Score/corpus: `make metrics` rewrites marked `README.md`/`ROADMAP.md` figures
from `docs/metrics.json` and the tree; `make check-numbers` verifies them and
never lowers floors. Unmarked figures are history. Landing refreshes suite
counts (`make metrics-suites`). People maintain `XML_FLOOR` and both ASan
floors; see `docs/metrics.json`.

A figure that is derived stays derived. `unit_suites` stays marked `"derived"`
in the ledger, not a number: `tools/ci/check_numbers.py` counts it from the
tree and lists it in `LANDING_SESSIONS`. Never copy a count; suite additions
make it stale.

## What "done" means

At length: `docs/rules/done.md`.

- **The checks**: `make test`, `make conformance`, `make js-conformance`,
  `make dom-conformance`, `make url-conformance`, `make xml-conformance`,
  `make wpt`, `make diff-trees`, `make diff-xml`, `make fuzz`. CI runs all
  of them: run them here first and push when they pass, not to find out
  whether they do. `make -j2 all && make -j2 test` says in a few minutes
  what CI will say about the unit suites of the plain build.
  **`python3 tools/ci/check_suites.py` and
  `python3 tools/ci/check_docs.py --base origin/main` are what CI's
  "Documentation shape" runs, in a second: run them before the last push.**
  `merge N` runs them itself while no run on the head has ended.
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
  (`docs/README.md`). `merge N` refuses a pull request whose third line names
  a phase and a finding and which lacks the file of one: it cannot be added
  afterwards.
- **The pull request rewrites its task to what is left**: the task's file in
  `docs/tasks/`, or its row of the table while the text is still there. When
  nothing is left it strikes the row's title through and takes nothing out
  ("The files every pull request changes", point 5);
  `python3 tools/tasks.py --done` lists the finished ones. `merge N` refuses
  a pull request whose `Task:` line names a row and which changes neither
  AGENTS.md nor a file of `docs/tasks/`.
- **Then `python3 tools/ci/check_pr.py merge N` says whether a watch takes
  it** ("Working together", point 3). You merge nothing: a landing session
  does, in its watch. When it says "do not merge", the pull request is
  finished: push nothing more to it and do not merge `main` into it,
  however far `main` has moved.

## What has gone wrong, and what to do about it

Most of what went wrong was a rule that was not looked up at the moment it
applied, so `tools/ci/check_pr.py` looks it up (it reads GitHub and changes
nothing there):

```bash
python3 tools/ci/check_pr.py            # what each open pull request claims, and how old its last commit is
python3 tools/ci/check_pr.py claim N    # right after opening #N
python3 tools/ci/check_pr.py merge N    # when #N is finished: does a watch take it?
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
  one you give up (or change its task in place: "A claim that changes its
  task", `docs/rules/gone-wrong-claims.md`), and say in it when it has to wait.
- **No push is not no agent**: a quiet claim is asked about, not taken, and
  not closed on the strength of its own page.
- **A finished pull request whose agent has gone quiet** is the landing
  session's to take or to carry. Another agent lands it only on the person's
  word; the file says how.
- **Nothing finished stays in a sandbox**: push it under `WIP:`, whatever is
  in the way.

**`main`** (`docs/rules/gone-wrong-main.md`)

- **Two pull requests that are each green can break `main` together**, which
  is what the run on the lot is for.
- **`gh pr merge` is a landing session's, and never yours** (since 10
  December 2026), and a pull request whose last commit carries `[skip ci]`
  has not been tested by anything.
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
  before it; one that measures time gives itself room in the sanitizer
  build (`#if defined(__SANITIZE_ADDRESS__)`) and the machine to itself
  once before it fails; a new check goes into the part of `make asan-core`
  it belongs with, which `tools/ci/check_ci_parts.py` fails when no job
  runs it. A run's time varies twofold: read `run_report.py N --times`.

- **A test with a date written into it fails for everybody on the day the
  clock passes it**: give the tool its "now" from the test.
  `bash tools/ci/clock_test.sh` runs the tools' tests 400 days ahead, and so
  does CI.

**The turn, and what a merge does to it** (`docs/rules/gone-wrong-turn.md`)

- **An agent works while its turn lasts, and not in between**: nothing wakes
  it. What has to happen is done before the reply, and the reply, which is
  all that reaches the person, says which pull request is merged, which is
  still open and why, and what they have to do before you can go on.
- **Every turn begins with `python3 tools/ci/check_pr.py`**, whatever the
  person wrote. Its last lines begin `!!` when a job of `main`'s newest
  run has failed ("Working together", point 6) and when your pull request
  was sent back or written about while you were away: read that first.
- **When your pull request has landed or is closed, the platform cuts the
  branch off**, minutes later, in the middle of the turn. Everything that
  needs GitHub comes before `landed N` says so. After it comes the reply:
  what has landed, and that the next task begins when the person presses
  Continue.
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
  **It comes back detached from its own branch too**: `git log --oneline
  -1` shows the branch's base and not your commit, while the branch on
  `origin` has everything and the pull request lists it. That is the
  sandbox, not lost work: `git rev-parse HEAD` against
  `git ls-remote origin refs/heads/BRANCH` says so before you redo
  anything. Nothing reads your tree before it merges (`check_pr.py merge
  N` asks GitHub), so a tree that does not hold what CI tested signs
  nothing.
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
| **Relative links in docs/ are written from the repo root and break on GitHub** ([task](docs/tasks/1404-relative-links-in-docs-are-written-from-the-root.md)) | | | |
| | | | |
| ~~**Eleven rows of "Open tasks" are done, and the table still says open**~~ **Done in #1590** ([task](docs/tasks/1574-eleven-rows-of-open-tasks-are-done.md)) | | | |
| ~~**Five more rows of "Open tasks" are done, and the table still says open**~~ **Done in #1619** ([task](docs/tasks/1619-five-more-rows-of-open-tasks-are-done.md)) | | | |
| | | | |
| ~~**Seven more rows of "Open tasks" are done, and the table still says open**~~ **Done in #1719** ([task](docs/tasks/1719-seven-more-rows-of-open-tasks-are-done.md)) | | | |
| | | | |
| ~~**`ARCHITECTURE.md`'s Known gaps contradicts the tree in four clauses**~~ **Done in #1479** ([task](docs/tasks/1443-the-frozen-known-gaps-list-contradicts-the-tree.md)) | | | |
| | | | |
| **Two of three defects left; one was taken in Phase 1572** ([task](docs/tasks/1492-what-the-newer-tests-reveal.md)) | | | |
| | | | |
| **Pixels are measured since Phase 120** ([task](docs/tasks/pixels-are-measured-since-phase-120.md)) | | | |
| | | | |
| ~~**The private JSON parser answers what `JSON.parse` answers**~~ **Done in Phase 1509** — the parser behind `fetch().json()`, a JSON module and an import map takes numbers by the grammar, refuses an unnamed escape and a raw control character, refuses content after the value, and defines `__proto__` as an own key ([phase](docs/phases/1509-the-private-json-parser-answers-what-json-parse-answers.md), [finding](docs/findings/1509-the-parser-had-a-language-of-its-own.md)) ([task](docs/tasks/1509-the-private-json-parser-answers-what-json-parse-answers.md)) | | | |
| | | | |
| ~~**`JSON.parse` walks a million levels of nesting**~~ **Done in Phase 1573** — both readers hold containers in a frame vector, not the C++ stack, so 1,000,000 arrays parse (`fetch().json()` too); reviver recursive, as the browser's; the writer too since Phase 1596 ([phase](docs/phases/1573-json-parses-a-million-levels-of-nesting.md), [finding](docs/findings/1573-both-json-readers-walked-the-native-stack.md)) ([task](docs/tasks/1573-json-parses-a-million-levels-of-nesting.md)) | | | |
| | | | |
| ~~**Response.error(), Response.redirect() and Response.json() are missing**~~ **Done in Phase 1627** ([phase](docs/phases/1627-response-error-redirect-and-json-answer-what-the-browser-does.md), [finding](docs/findings/1627-response-statics-were-not-functions.md)) ([task](docs/tasks/1627-response-error-redirect-and-json-are-missing.md)) | | | |
| | | | |
| ~~**A rule may not be inserted in front of an `@import`**~~ **Done in Phase 1541** — a style rule, a media rule, a `@supports`, a `@keyframes`, a `@font-face` or a `@container` asked for where an `@import` would end up behind it throws `HierarchyRequestError`; a `@layer` statement and another `@import` may still come first ([phase](docs/phases/1541-a-rule-may-not-be-inserted-in-front-of-an-import.md), [finding](docs/findings/1541-the-import-side-of-the-ordering-was-unchecked.md)) ([task](docs/tasks/1541-a-rule-may-not-be-inserted-in-front-of-an-import.md)) | | | |
| | | | |
| ~~**An invalid token in a box shorthand leaves the others applied**~~ **Done in Phase 1382** ([phase](docs/phases/1382-an-invalid-token-in-a-box-shorthand-leaves-the-others-applied.md), [finding](docs/findings/1382-the-split-keeps-the-parts-that-parse.md)) ([task](docs/tasks/1344-an-invalid-token-in-a-box-shorthand-leaves-the-others-applied.md)) | | | |
| | | | |
| ~~**A lone `inherit` answers getComputedStyle, not the used style**~~ **Done in Phase 1388** ([phase](docs/phases/1388-a-lone-css-wide-keyword-answers-the-cascade.md), [finding](docs/findings/1388-a-lone-css-wide-keyword-never-reached-the-cascade.md)) ([task](docs/tasks/1344-a-lone-inherit-answers-getcomputedstyle-not-the-used-style.md)) | | | |
| | | | |
| **Reftest pairs from web-platform-tests are graded by pixel agreement since Phase 714** ([task](docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)) | | | |
| | | | |
| **The WPT listing is measured at one wall clock and read at two** ([task](docs/tasks/1493-the-wpt-listing-is-measured-at-one-wall-clock-and-read-at-two.md)) | | | |
| | | | |
| ~~**The reftest copy (tests/wpt-reftests) has no date, so no run says how old it is**~~ **Done in #1563** ([pull request](https://github.com/kb019063-hue/jarvis-worker/pull/1563), no phase: a check in the runner and a document) ([task](docs/tasks/1563-the-reftest-copy-has-no-date.md)) | | | |
| | | | |
| **An absolutely positioned box among text: an inline one is never painted, a block one breaks its line** ([task](docs/tasks/873-an-absolutely-positioned-box-among-text.md)) | | | |
| | | | |
| ~~**A sticky box sticks to its scrollport**~~ **Done in Phase 1367** — `position: sticky` is a `Position`, in flow and a layer, shifted into its scrollport's view rectangle and clamped to its containing block ([phase](docs/phases/1367-a-sticky-box-sticks-to-its-scrollport.md), [finding](docs/findings/1367-sticky-was-a-word-the-cascade-dropped.md)) ([task](docs/tasks/1367-a-sticky-box-sticks-to-its-scrollport.md)) | | | |
| | | | |
| **A declaration list, parsed and serialised by three implementations** ([task](docs/tasks/847-a-declaration-list-parsed-and-serialised.md)) | | | |
| | | | |
| **Comment token boundaries outside concrete margin separators** ([task](docs/tasks/1315-comment-token-boundaries.md)) | | | |
| | | | |
| **A stylesheet's rule list, inserted, deleted and read by three implementations** ([task](docs/tasks/853-a-stylesheet-s-rule-list-inserted-and-deleted.md)) | | | |
| | | | |
| **A misplaced `@import` throws the wrong error** ([task](docs/tasks/853-a-misplaced-import-throws-the-wrong-error.md)) | | [phase 1179](docs/phases/1179-an-import-is-a-stylesheet-the-page-can-read.md) | mended 35, LOST 0 |
| | | | |
| **A group rule is serialised on one line** ([task](docs/tasks/853-a-group-rule-is-serialised-on-one-line.md)) | | | |
| | | | |
| ~~**An attribute selector keeps its source quotes**~~ **Done in Phase 891** ([phase](docs/phases/891-attribute-value-serialization.md)) ([task](docs/tasks/853-an-attribute-selector-keeps-its-source-quotes.md)) | | | |
| | | | |
| **`::part()` styles a shadow tree's parts from the outer document** ([task](docs/tasks/1569-part-styles-a-shadow-tree-from-the-outer-document.md)) | | | |
| | | | |
| | | | |
| **A walk of a tree, two objects, by three implementations** ([task](docs/tasks/881-a-walk-of-a-tree-two-objects.md)) | | | |
| | | | |
| **A selection, its anchor and its focus, by three implementations** ([task](docs/tasks/894-a-selection-its-anchor-and-its-focus.md)) | | | |
| | | | |
| [Accessibility beyond Element’s ARIA string reflection](docs/tasks/1421-accessibility-beyond-aria-strings.md) | `src/js/DomElementBindings.cpp`, `src/js/DomHtmlBindings.cpp`, `include/litebird/dom/Element.hpp` | Phase 1421 | L |
| | | | |
| ~~**A CSSOM rewrite after restoring style keeps the rounded integer**~~ **Done in Phase 1599** ([phase](docs/phases/1599-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md), [finding](docs/findings/1599-the-style-wrapper-kept-a-block-the-attribute-had-lost.md)) ([task](docs/tasks/1533-a-cssom-rewrite-after-restoring-style-keeps-the-rounded-integer.md)) | | | |
| | | | |
| **`font-variant`'s other components are dropped** ([task](docs/tasks/1349-small-caps-a-font-does-not-have.md)) | | [phase 1349](docs/phases/1349-font-variant-caps-asks-the-font-for-its-caps.md), [phase 1395](docs/phases/1395-small-caps-a-font-does-not-have-are-synthesized.md), [phase 1487](docs/phases/1487-font-feature-settings-asks-the-font-for-its-caps.md) (the raw tags), [phase 1506](docs/phases/1506-canvas-synthesised-caps-paint-at-the-size-they-measure.md) | found by 1349 |
| | | | |
| **The objects a tree hands out, by three implementations** ([task](docs/tasks/913-the-objects-a-tree-hands-out.md)) | | | |
| | | | |
| **Duplicate declarations keep their first collection index** ([task](docs/tasks/1256-duplicate-declarations-keep-their-first-index.md)) | | | |
| | | | |
| **A dispatch, its three phases and its listeners, by three implementations** ([task](docs/tasks/925-a-dispatch-its-phases-and-its-listeners.md)) | | | |
| | | | |
| **A form's state, its validity and its data, by three implementations** ([task](docs/tasks/945-a-forms-state-its-validity-and-its-data.md)) | | | |
| | | | |
| **The accessibility tree does not exist** ([task](docs/tasks/1368-the-accessibility-tree-does-not-exist.md)) | | | |
| | | | |
| **When a DOM call throws, and with what, by three implementations** ([task](docs/tasks/969-when-a-dom-call-throws.md)) | | | |
| | | | |
| **One declaration, every door it can be written at, by three implementations** ([task](docs/tasks/973-one-declaration-every-door.md)) | | | |
| | | | |
| | | | |
| **A string is not serialised canonically** ([task](docs/tasks/847-a-string-is-not-serialised-canonically.md)) | | | |
| | | | |
| **A style declaration's API, written and read back by three implementations** ([task](docs/tasks/814-a-style-declarations-api.md)) | | | |
| | | | |
| **`transition` is a list of layers, and reads back from them** ([task](docs/tasks/962-a-transition-sets-four-longhands-not-five.md)) | | | |
| | | | |
| **A computed-style differential: the same declarations, read back by three implementations** ([task](docs/tasks/806-a-computed-style-differential.md)) | | | |
| | | | |
| **The `background` read after a later `background-color` shows only the colour** ([task](docs/tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md)) | `src/js/DomStyleBindings.cpp` | [phase 1000](docs/phases/1000-a-computed-background-composes-every-longhand.md), [finding 1000](docs/findings/1000-the-six-answers-a-computed-background-gave-short.md) | |
| | | | |
| **`all: revert` and `all: unset` leave an earlier `font-size`, `color` or `background-color` of the same rule drawn** ([task](docs/tasks/861-all-revert-and-all-unset-leave-an-earlier-declaration-drawn.md)) | | | |
| | | | |
| **`all: revert` drops what the user-agent sheet sets, except `display`** ([task](docs/tasks/861-all-revert-drops-what-the-user-agent-sheet-sets.md)) | | | |
| | | | |
| **Layout has a user-agent sheet of its own: a list has no marker and no indent, a `form` is inline, an `hr` is nothing** ([task](docs/tasks/873-layout-has-a-user-agent-sheet-of-its-own.md)) | | | |
| | | | |
| **A `calc()` in a declaration is echoed as written where the references write its canonical form** ([phase](docs/phases/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.md), [finding](docs/findings/1142-a-product-term-was-not-parenthesized.md)) ([task](docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md)); the layout calculator's `abs()` and `sign()` since Phase 1480 | | | |
| | | | |
| **The reference-engine diff found four layout defects; `flex-grow` is a weight since Phase 710, `grid-auto-rows` reaches the implicit rows since Phase 712 and the table's UA spacing since Phase 709, a grid span since Phases 723 and 739, and explicit empty rows since Phase 758; named grid lines and implicit grid columns remain open** ([task](docs/tasks/704-the-reference-engine-laid-out-differently.md)) | | | |
| | | | |
| **Paint order is Appendix E since Phase 135** ([task](docs/tasks/paint-order-is-appendix-e-since-phase-135.md)) | | | |
| | | | |
| **HTTP authentication is whole except for the parts that need a prompt or a proxy.** ([task](docs/tasks/http-authentication-is-whole-except-for-the-parts-that-need.md)) | | | |
| | | | |
| **A page is parsed and run with the user's own rights** ([task](docs/tasks/1368-a-page-is-parsed-and-run-with-the-users-own-rights.md)) | | | |
| | | | |
| **`FormData` bodies reach the wire as `multipart/form-data` since Phase 488** ([task](docs/tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md)) | | | |
| | | | |
| **IndexedDB does not exist** ([task](docs/tasks/1368-indexeddb-does-not-exist.md)) | | | |
| | | | |
| **Service workers do not exist** ([task](docs/tasks/1368-service-workers-do-not-exist.md)) | | | |
| | | | |
| **General ES-module semantics and transferable messaging remain open; a transferred `MessagePort` crosses agents and a failed read is `messageerror` since Phase 824** ([task](docs/tasks/general-es-module-semantics-and-transferable-messaging.md)) ([phase](docs/phases/824-transferred-messageports-cross-agents.md), [finding](docs/findings/824-a-port-rides-the-packet.md)) | | | |
| | | | |
| **The exception a `DOMException` is made in is the receiver's realm** ([task](docs/tasks/the-exception-a-domexception-is-made-in-is-the-receivers.md)) | | | |
| | | | |
| **`TextDecoder` and `TextEncoder` reach script, and the decoder reads in pieces since Phase 163.** ([task](docs/tasks/textdecoder-and-textencoder-reach-script-and-the-decoder.md)) | | | |
| | | | |
| **A global declaration is a property of the global object, and now has a descriptor, since Phase 199** ([task](docs/tasks/a-global-declaration-is-a-property-of-the-global-object-and.md)) | | | |
| | | | |
| **The harness's evalScript runs a script** ([task](docs/tasks/1532-the-harnesss-evalscript-runs-a-script.md)) | | | |
| | | | |
| **The refused `delete` and its message are done since Phase 123** ([task](docs/tasks/the-refused-delete-and-its-message-are-done-since-phase-123.md)) — done in [Phase 1094](docs/phases/1094-a-refused-delete-names-its-object.md) | | | |
| | | | |
| **An array method no longer copies its receiver, since Phase 129** ([task](docs/tasks/an-array-method-no-longer-copies-its-receiver-since-phase.md)) | | | |
| | | | |
| **An array's places are not counted by the collector's threshold** ([task](docs/tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md)) | | | |
| | | | |
| ~~**`AggregateError` exists since Phase 285**~~ **Done in Phase 285** ([phase](docs/phases/285-an-error-that-collects.md)) ([task](docs/tasks/aggregateerror-exists-since-phase-285.md)) | | | |
| | | | |
| **A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** ([task](docs/tasks/a-definition-names-the-function-it-makes-and-a-spread-of-a.md)) | | | |
| | | | |
| **What a function is, in small** ([task](docs/tasks/what-a-function-is-in-small.md)) | | | |
| | | | |
| ~~**Date's GMT and UTC names denote the same function since Phase 566**~~ **Done in Phase 566** ([phase](docs/phases/566-date-gmt-alias.md)) ([task](docs/tasks/dates-gmt-and-utc-names-denote-the-same-function-since.md)) | | | |
| | | | |
| ~~**The legacy Date year setter exists since Phase 576**~~ **Done in Phase 1201** ([phase](docs/phases/1201-rows-done.md), [finding](docs/findings/1201-rows-done.md)) ([task](docs/tasks/the-legacy-date-year-setter-exists-since-phase-576.md)) | | | |
| | | | |
| | | | |
| **Annex B's legacy `RegExp` statics and `compile` since Phase 1077** ([task](docs/tasks/1077-the-legacy-regexp-statics-and-compile.md)) | | | |
| | | | |
| ~~**Date numeric timezone offsets are range-checked since Phase 569**~~ **Done in Phase 1201** ([phase](docs/phases/1201-rows-done.md), [finding](docs/findings/1201-rows-done.md)) ([task](docs/tasks/date-numeric-timezone-offsets-are-range-checked-since-phase.md)) | | | |
| | | | |
| ~~**Legacy Date time fields are bounded since Phase 584**~~ **Done in Phase 584** ([phase](docs/phases/584-date-legacy-overflow.md)) ([task](docs/tasks/legacy-date-time-fields-are-bounded-since-phase-584.md)) | | | |
| | | | |
| ~~**Date month normalization avoids an unsafe cast since Phase 594**~~ **Done in Phases 594 and 1343** ([phase](docs/phases/594-date-month-overflow.md), [phase](docs/phases/1343-the-year-a-date-may-name-ends-at-a-million-not-four-hundred-thousand.md)) ([task](docs/tasks/date-month-normalization-avoids-an-unsafe-cast-since-phase.md)) | | | |
| | | | |
| **A local Date wall clock the zone skips or repeats takes the offset from before the transition since Phase 615** ([task](docs/tasks/a-local-date-wall-clock-the-zone-skips-or-repeats-takes-the.md)) | | | |
| | | | |
| ~~**`Reflect.get` and `Reflect.set` use the receiver they are given, since Phase 414**~~ **Done in Phases 414 and 462** ([phase](docs/phases/414-the-receiver-nobody-passed.md), [phase](docs/phases/462-reflect-set-defines-on-receiver.md)) ([task](docs/tasks/reflect-get-and-reflect-set-use-the-receiver-they-are-given.md)) | | | |
| | | | |
| ~~**A `JSON.parse` reviver is told the text it read, since Phase 405**~~ **Done in Phase 405** ([phase](docs/phases/405-the-reviver-was-never-told-what-it-read.md)) ([task](docs/tasks/a-json-parse-reviver-is-told-the-text-it-read-since-phase-2.md)) | | | |
| | | | |
| **What an iterator still is not** ([task](docs/tasks/what-an-iterator-still-is-not.md)) | | | |
| | | | |
| ~~**XML serialization writes `xmlns=""` when it means something, since Phase 360**~~ **Done in Phase 360** ([phase](docs/phases/360-xmlns-empty-is-a-declaration.md)) ([task](docs/tasks/xml-serialization-writes-xmlns-when-it-means-something.md)) | | | |
| | | | |
| **Three text properties keep whatever value they are handed: `text-decoration-style`, `text-underline-position` and `text-overflow` had no grammar** ([task](docs/tasks/three-text-properties-keep-whatever-value-they-are-handed.md)) | | | |
| | | | |
| **All three `text-decoration` lines are painted since Phase 217** ([task](docs/tasks/all-three-text-decoration-lines-are-painted-since-phase-217.md)) | | | |
| | | | |
| **Background images paint `url()` bitmaps since Phase 662 (Phase 423 built the full root layout box); radial/conic/repeating gradients, `background-clip`/`origin`/`attachment`, multiple layers and the shorthand's position/size pairs remain open.** ([task](docs/tasks/general-vertical-margin-collapse-is-done-phase-376-full.md)) | | | |
| | | | |
| ~~**`-webkit-background-clip: text` is not read, where `background-clip: text` is**~~ **Read as the same property in Phase 904** ([task](docs/tasks/868-webkit-background-clip-text-is-not-read.md)) ([phase](docs/phases/904-webkit-background-clip-is-the-plain-name.md), [finding](docs/findings/904-the-prefixed-name-was-not-the-property.md)) | | | |
| | | | |
| **Terminal viewport clipping and ink** ([task](docs/tasks/terminal-viewport-clipping-and-ink.md)) | | | |
| | | | |
| **GC leak audit & native-capture tracing** ([task](docs/tasks/gc-leak-audit-native-capture-tracing.md)) | | | |
| | | | |
| **HTTPS certificate test coverage remains partial.** ([task](docs/tasks/https-certificate-test-coverage-remains-partial.md)) | | | |
| | | | |
| **A built-in constructor refuses a call since Phase 396** ([task](docs/tasks/a-built-in-constructor-refuses-a-call-since-phase-396.md)) | | | |
| | | | |
| **A canvas has an origin-clean flag since Phase 237, and `drawImage` is what can taint it; since Phase 720 the `<img>` source fetches on demand (a draw before layout paints) and the four unusable sources — no `src`, a failed fetch, undecodable bytes, a closed `ImageBitmap` — return without drawing instead of throwing, while a wrong-kind argument keeps its `TypeError`; `OffscreenCanvas` transfer is still open.** ([task](docs/tasks/a-canvas-has-an-origin-clean-flag-since-phase-237-and.md)) | | | |
| | | | |
| **A sheet's rule list has no `@import`, `@namespace` or `@layer` statement, `insertRule` refuses the ones a browser takes, and with no index it appends** ([task](docs/tasks/947-a-sheets-rule-list-has-no-import-namespace-or-layer-statement.md)) | | | |
| | | | |
| **A generated box is always an inline run: `display: block`, a height, a vertical margin and `clear` do nothing on `::before` and `::after`, and a clearfix does not contain its floats — laid out as its rule says since Phase 1305, its floated box measured from its text since Phase 1575** ([task](docs/tasks/972-a-generated-box-is-always-an-inline-run.md)) | | | |
| | | | |
| **The computed `content` of an element is its text as written: a list of strings is not one string, `attr()` is not the attribute's text, `none` is not `normal`; and a `content` that is none is kept** ([task](docs/tasks/972-the-computed-content-of-an-element-is-its-text-as-written.md)) | | | |
| | | | |
| **An inline element that is a flex item has no rectangle: `getBoundingClientRect` is empty, `offsetWidth` is 0 and the computed `display` is `inline`, for a `span` or an `a` in a flex container** ([task](docs/tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)) | | | |
| | | | |
| **The tree a rule comes from, after Phase 909: `:host-context()` is painted over the document's rule, an inline `!important` over the tree's, a host inside a shadow tree is not styled by its own tree, a `::slotted()` rule paints nothing, and `:host(.c) span` loses to `span`** ([task](docs/tasks/999-the-tree-a-rule-comes-from-what-phase-909-left.md)) | | | |
| | | | |
| **What is painted and what `getComputedStyle` says disagree about cascade layers, `revert-layer` and `revert`: each is right where the other is wrong** ([task](docs/tasks/999-what-is-painted-and-what-getcomputedstyle-says-disagree-about-layers.md)) | | [phase 1218](docs/phases/1218-getcomputedstyle-ranks-a-rule-by-its-layer.md) | Both cascades rank by layer and read `revert-layer` and `revert` since Phase 1218, ten of the row's eleven rows agreeing with Chromium 158; a paused animation's value still differs in both |
| | | | |
| **The canvas interfaces keep their members on the object** ([task](docs/tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)) | | | |
| | | | |
| **A removed frame's HTML canvas still records paths** ([task](docs/tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)) | | | |
| | | | |
| **A `MessageEvent`'s `ports` is an array a page may write to: the browser's is frozen (`e.ports.push`, an index write and `length = 0` all throw there); the constructor converts neither `ports` nor `source`; the window of a frame — removed from the document, or whose realm has ended — is refused as `source`; an iterable given as `ports` with no end stops the engine; a member asked of a receiver that is not its interface answers where the browser throws, a saved getter refuses an event whose prototype a page took away, or a frame's** ([task](docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md)) | | | |
| | | | |
| **HTML canvas restore rewrites translucent colours and author-defined shadows** ([task](docs/tasks/1043-html-restore-rewrites-colours-and-own-shadows.md)) | | | |
| | | | |
| **A canvas operation that reads the destination stops at the shape: `copy` leaves what the shape misses, and `source-in`, `source-out`, `destination-in`, `destination-atop` do the same** ([task](docs/tasks/a-canvas-operation-that-reads-the-destination-stops-at-the.md)) | | | |
| | | | |
| **Offscreen restore leaves stale colour, width and composite mirrors** — an invalid drawing-state assignment is ignored since Phase 1246 ([phase](docs/phases/1246-an-invalid-canvas-assignment-is-ignored.md), [finding](docs/findings/1246-an-invalid-assignment-corrupted-the-drawing-state.md)), so the state a `save()` copies is one the browser could have had; the width-conversion, `currentColor` and prototype pieces stay open ([task](docs/tasks/1043-offscreen-colour-mirrors-remain-stale.md)) | | | |
| | | | |
| **A float that comes after text on its line stands a line down and the text after it wraps, and since Phase 940 that reaches a floated `span`, link or inline-block too; an absolutely positioned element with no offsets stands at the start of its line** ([task](docs/tasks/957-a-float-after-text-on-its-line-stands-a-line-down.md)) | | | |
| | | | |
| ~~**A multi-layer `background` keeps its relative urls, and a `border-image` shorthand is not read back in full**~~ **Done in Phases 963 and 1522** ([phase](docs/phases/963-computed-url-is-made-absolute.md), [phase](docs/phases/1522-a-border-image-shorthand-reads-back-in-full.md)) ([task](docs/tasks/963-a-layered-background-and-a-border-image-keep-their-text.md)) | | | |
| | | | |
| ~~**Images are sampled bilinearly since Phase 382, and the two properties that choose it exist; since Phase 885 a footprint wider than the 64-tile-pixel bound takes a mip level, for `drawImage` and patterns alike, and a parallelogram-aware sampler for a shear's box remains open.**~~ **Done in Phase 1581** ([task](docs/tasks/images-are-sampled-bilinearly-since-phase-382-and-the-two.md)) | | | |
| | | | |
| **`object-position` reads back the text that was written instead of a position: `center` where Chromium answers `center center` and `50% 50%`** ([task](docs/tasks/1552-object-position-is-read-back-as-a-position.md)) | | | |
| | | | |
| **AVIF still pictures read their alpha auxiliary item since Phase 1441; grids, animations and `irot`/`imir`/`clap` stay refused** ([task](docs/tasks/1441-avif-still-pictures-alpha-grids-animations.md)) | `src/render/AvifContainer.cpp`, `src/render/ImageDecoder.cpp` | [phase 1441](docs/phases/1441-avif-alpha-auxiliary-item.md) | The alpha channel matched libheif sample for sample on every fixture; the trailing-bit strictness defect the fixtures route around is recorded in the phase file for a future pull request |
| | | | |
| ~~**Canvas `filter` exists since Phase 406**~~ **Done in Phase 406** ([phase](docs/phases/406-canvas-filter.md)) ([task](docs/tasks/canvas-filter-exists-since-phase-406.md)) | | | |
| | | | |
| **Canvas text styles exist since Phase 417; since Phase 717 an `ex` is the font's measured x-height in both length parsers and `textRendering`'s `optimizeSpeed` unkerns when `fontKerning` is `auto`; since Phase 1483 `letterSpacing` spaces every character (the last one's gap in the advance, not the ink) and a non-zero one turns the optional ligatures off, 70 of 70 fresh-canvas Chromium readings within 0.02px; since Phase 1529 `optimizeSpeed` drops the optional ligatures (`AB` 32 -> 44 on the `977-space` fixture) and keeps `calt`; `fontVariantCaps` asks the face for its features since Phase 1392.** ([task](docs/tasks/canvas-text-styles-exist-since-phase-417.md)) | | | |
| | | | |
| ~~**`Path2D` exists since Phase 426**~~ **Done in Phase 426** ([phase](docs/phases/426-path2d.md)) ([task](docs/tasks/path2d-exists-since-phase-426.md)) | | | |
| | | | |
| **A `Path2D` preserves all four `roundRect` radii since Phase 443** ([task](docs/tasks/a-path2d-preserves-all-four-roundrect-radii-since-phase-443.md)) | | | |
| | | | |
| **`roundRect` preserves elliptical corner radii since Phase 454** ([task](docs/tasks/roundrect-preserves-elliptical-corner-radii-since-phase-454.md)) | | | |
| | | | |
| **Canvas shadows exist since Phase 391; since Phase 677 the capture keeps off-canvas pixels and the blur buffer is the capture's bounding box plus the blur's reach; since Phase 693 the filter reads the same off-canvas sources over a plane covering canvas and every source band.** ([task](docs/tasks/canvas-shadows-exist-since-phase-391.md)) | | | |
| | | | |
| **Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs and WebGL 1/2 — measured since Phase 229; MP4/Ogg since 1464, WebM since 1505, MP3 since 1537, MPEG-TS since 1566, MP3's layers I/II decode since 1567, MPEG-PS since 1591** ([task](docs/tasks/audio-video-htmlmediaelement-mediasource-web-audio.md)) | `src/render/Mp4Container.cpp`, `src/render/OggContainer.cpp`, `src/render/WebmContainer.cpp`, `src/render/Mp3Container.cpp`, `src/render/MpegTsContainer.cpp`, `src/render/MediaAudioCodecs.cpp`, `src/render/MpegPsContainer.cpp` | [phase 1464](docs/phases/1464-media-container-demux.md) | PCM matches ffmpeg; MPEG audio within a recorded s16 step; rest refuses with reasons |
| | | | |
| **WebRTC does not exist** ([task](docs/tasks/1368-webrtc-does-not-exist.md)) | | | |
| | | | |
| **The tree-walker's per-iteration cost is measured since Phase 204** ([task](docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md)) | | | |
| | | | |
| **A page's cost is measured beside Chromium since Phase 1030** ([task](docs/tasks/1030-a-page-s-cost-is-measured-beside-chromium.md)) | | | |
| | | | |
| **The bytecode VM has a differential oracle since Phase 259** ([task](docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md)) | | | |
| | | | |
| **WebAssembly 2.0 runs, without SIMD and without what came after it** ([task](docs/tasks/1368-webassembly-runs-since-phase-1368.md)) | | | |
| | | | |
| **Every waiting animation callback runs in one frame** ([task](docs/tasks/1476-every-waiting-animation-callback-runs-in-one-frame.md)) | | | |
| | | | |
| ~~**`::before` and `::after` generate since Phase 215**~~ **Done in Phase 215** ([phase](docs/phases/215-the-icon-that-had-no-box.md)) ([task](docs/tasks/before-and-after-generate-since-phase-215.md)) | | | |
| | | | |
| **The geometry a script reads disagrees with the painted layout.** ([task](docs/tasks/the-geometry-a-script-reads-disagrees-with-the-painted.md)) | | | |
| | | | |
| ~~**`<dialog>` gets its UA box and centring since Phase 223**~~ **Done in Phase 223** ([phase](docs/phases/223-the-dialog-that-was-never-given-a-box.md)) ([task](docs/tasks/dialog-gets-its-ua-box-and-centring-since-phase-223.md)) | | | |
| | | | |
| **A shadow tree's `:host` rules do not reach the host element's own style** ([task](docs/tasks/799-a-shadow-trees-host-rules-do-not-reach-the-host-elements-own-style.md)) | | | |
| | | | |
| **A generated box's used size is not answered for a flex item that grows, a vertical writing mode or a legacy display keyword** ([task](docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md)); the size bounds' two spellings and the min sizes' initial `auto` since Phases 1504, 1547, and the logical sizes' push into the box and the used reads since Phase 1584 | | | |
| | | | |
| **`getComputedStyle` answers the element's own style for `::first-line` and every other pseudo-element** ([task](docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md)) | | | |
| | | | |
| **The record of a written sheet ends when the browser's sheet does** ([task](docs/tasks/1107-the-record-of-a-written-sheet-ends-when-the-browsers-does.md)) | | | |
| | | | |
| ~~**An `inline-flex` or `inline-grid` box is laid out as a block-level box: it is as wide as its containing block**~~ **Done in Phases 848, 1181 and 1276** ([phase](docs/phases/848-a-computed-display-is-the-pair.md), [phase](docs/phases/1181-inline-flex-and-inline-grid-are-laid-out-as-block-level-boxes.md), [phase](docs/phases/1276-an-inline-element-that-is-a-flex-item-has-a-rectangle.md)) ([task](docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md)) | | | |
| | | | |
| **`font: inherit` on a `button` is not applied by the layout: the user-agent font stays** ([task](docs/tasks/990-font-inherit-on-a-button-is-not-applied-by-the-layout.md)) | | | |
| | | | |
| **The layout does not read `writing-mode`: a `vertical-rl` block is laid out as a horizontal one** ([task](docs/tasks/990-the-layout-does-not-read-writing-mode.md)) | | | |
| | | | |
| **A float inside an inline box is not laid out** ([task](docs/tasks/990-a-float-inside-an-inline-box-is-not-laid-out.md)) | | | |
| | | | |
| **The widest word is estimated at 0.55em a character, so a min-content width is narrower than the word** ([task](docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md)) | | | |
| | | | |
| **A generated box's used size is not answered for `counter()`, `counters()`, `open-quote` or `var()` content, nor for `pre-line` text** ([task](docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)) | | | |
| | | | |
| ~~**An inline box's rectangle is as tall as its line-height, where Chromium 158 gives the font's own height**~~ **Done in Phases 1212, 1253 and 1422** ([phase](docs/phases/1212-an-inline-boxs-rectangle-is-the-fonts-own-height.md), [phase](docs/phases/1253-an-inline-boxs-content-area-stands-in-its-half-leading.md), [phase](docs/phases/1422-a-smaller-font-in-a-short-line.md)) ([task](docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md)) | | | |
| | | | |
| **A line box is as tall as its strut's line-height, not as the face's ink that spills out of it; since Phase 1503 a short replaced inline no longer shortens the line — a 4px picture in `font:16px/8px monospace` is 9 tall, as Chromium 158 answers, and 22 of 22 ladder rows agree** ([task](docs/tasks/a-line-box-is-as-tall-as-its-struts-line-height-not-as-the.md)) | | | |
| | | | |
| **Atomic inline placement across wrapped bidi lines still differs from Chromium** ([task](docs/tasks/1446-atomic-inline-placement-across-wrapped-bidi-lines.md)) | | | |
| | | | |
| **An inline box's background colour is painted over its line box, and a gradient on it is not painted** ([task](docs/tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md)) | | | |
| | | | |
| ~~**A table cell's 1px padding is answered by `getComputedStyle` and not laid out**~~ **Done in Phase 1112** ([phase](docs/phases/1112-table-cell-padding.md), [finding](docs/findings/1112-table-cell-padding.md)) ([task](docs/tasks/990-a-table-cells-1px-padding-is-answered-and-not-laid-out.md)) | | | |
| | | | |
| **A feature of the block size in a container query is not evaluated, even on a `size` container** ([task](docs/tasks/876-a-block-size-feature-in-a-container-query.md)) | | | |
| | | | |
| ~~**Layout and paint find a query container by its id or its `style` attribute only, and `getComputedStyle` reads a container query another way**~~ **Done in Phase 1275** ([phase](docs/phases/1275-a-query-container-is-found-however-its-rule-names-it.md), [finding](docs/findings/1275-a-query-container-is-found-by-its-id-only.md)) ([task](docs/tasks/861-a-query-container-is-found-by-its-id-only.md)) | | | |
| | | | |
| **`matchMedia` and a sheet's `media` attribute honour `not` and `only` since Phase 949, an unknown media type matches nothing (`not bogus` matches) and an unknown or malformed feature cannot match — the landing session's keep-true tables kept, a query that ends inside a parenthesis closed where the text ends, and the window the evaluator asks is the page's own viewport.** ([task](docs/tasks/868-matchmedia-and-a-sheets-media-drop-not.md)) | | | |
| | | | |
| **Adjacent Latin composition asks the font (Phase 234, finding 238).** ([task](docs/tasks/adjacent-latin-composition-asks-the-font-phase-234-finding.md)) | | | |
| | | | |
| **WOFF2 and CFF webfonts remain unsupported (Phase 652)** ([task](docs/tasks/652-woff2-and-cff-webfonts.md)) | | | |
| | | | |
| **General font-family character and cluster fallback (Phase 656)** ([task](docs/tasks/656-general-family-list-fallback.md)) | | | |
| | | | |
| **Danda loses paragraph context at word and digit boundaries** ([task](docs/tasks/927-danda-loses-paragraph-context.md)) | | | |
| | | | |
| **`getComputedStyle` answers for an element of a document that has no window, where the browser gives the empty string** ([task](docs/tasks/a-document-without-a-window-has-computed-styles.md)) | | | |
| | | | |
| **A removed frame's retained document and elements lose their accessors** ([task](docs/tasks/1111-a-removed-frames-document-loses-its-accessors.md)) | | | |
| | | | |
| **A page's callbacks are cut after 100,000 without a word: a page that waits 240 ms by asking the clock in zero timeouts never gets there** ([task](docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md)) | | | |
| | | | |
| **A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`, `mask-image` or a paused animation is painted as if the rule were not there** ([task](docs/tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)) | | | |
| | | | |
| **A float, a box with `overflow` other than `visible` and an inline-block grow to their lowest float although they have a height of their own** ([task](docs/tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md)) | | | |
| | | | |
| **A line is only as high as the inline-flex or inline-grid on it** ([task](docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md)) | | | |
| | | | |
| **An `inline-flex` box is aligned by its last item's baseline, not its first's** ([task](docs/tasks/1546-an-inline-flex-box-is-aligned-by-its-first-items-baseline.md)) | | | |
| | | | |
| **A layered `background`'s computed position is out of order, and a one-layer `background` drops a later longhand's list** ([task](docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md)) | | | |
| | | | |
| **A `calc()` in an `<integer>` slot is refused where the browser keeps it: `z-index: calc(1 + 2)`, `order: calc(2 + 3)` and `column-count: calc(1 + 1)` are no declaration here, and their computed value is the integer the calculation makes, rounded half up and clamped to the property's range** ([task](docs/tasks/1237-a-calc-that-makes-an-integer.md)) | | | |
| | | | |
| **A property with an initial value and no grammar takes any text: `orphans`, `widows` and `tab-size` since Phase 1248, `zoom` since 1259, and the calculator's quotient — a length divided by a length is a number — in Phase 1475** ([phase](docs/phases/1475-a-length-divided-by-a-length-is-a-number.md), [finding](docs/findings/1475-the-calculator-had-no-quotient.md)) ([task](docs/tasks/1248-orphans-and-widows-are-integers-with-a-floor.md)) | | | |
| | | | |
| **`aspect-ratio` had no grammar: `red`, `-1`, `16/` and `50%` were declarations, `16/9` was never `16 / 9`, and `CSS.supports` said true to `red`** ([task](docs/tasks/1267-aspect-ratio-is-a-ratio-with-spaces.md)) | | | |
| | | | |
| **`letter-spacing` and `word-spacing` do not reach the terminal grid; SVG `<text>` does since Phase 1352, and since Phase 1465 a non-zero `letter-spacing` turns off the optional ligatures, so `fi` at `10px` is two glyphs and two spaces as Chromium puts it** ([phase](docs/phases/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.md), [finding](docs/findings/1465-the-ligature-outlived-the-spacing.md)) ([phase](docs/phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md)) ([task](docs/tasks/1320-the-rest-of-the-two-word-separations.md)) | | | |
| | | | |
| **SVG presentation properties do not see the cascade: a `<style>` rule for `letter-spacing`, `font-size` or `fill` reaches no SVG element** ([task](docs/tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)) | | | |
| | | | |
| ~~**The layout never reads `aspect-ratio`: a box with a definite width takes no height from its ratio**~~ **Done in Phase 1279** ([task](docs/tasks/1267-the-layout-never-reads-aspect-ratio.md)) | | | |
| | | | |
| | | | |
| **scrollIntoView: transformed geometry and asynchronous boundaries** ([task](docs/tasks/1373-scroll-into-view-boundaries.md)) | | | |
| | | | |
| ~~**The user-agent body colour paints `#222222` where the browser and the object model answer black**~~ **Done in Phase 1481** ([phase](docs/phases/1481-the-user-agent-body-colour-is-the-initial-black.md), [finding](docs/findings/1481-the-body-colour-the-two-cascades-disagreed-on.md)) ([task](docs/tasks/1481-the-user-agent-body-colour-paints-where-the-browser-and-the-object-model-answer-black.md)) | | | |
| | | | |
| **The `Error.prototype.stack` setter does not ask a proxy receiver, and compares against the wrong realm's prototype** ([task](docs/tasks/1448-the-error-stack-setter-does-not-ask-a-proxy-receiver.md)) | src/js/JsOps.cpp | [phase 1448](docs/phases/1448-the-stack-setter-asks-the-receiver-first.md), [finding 1448](docs/findings/1448-the-stack-setter-compared-against-the-wrong-realm-and-skipped-the-proxy.md) | 5 test262 tests in built-ins/Error gained (93/93); realm A's setter on realm B's Error.prototype recursed to a RangeError, and a proxy receiver's traps never fired |
| | | | |
| **An error a built-in throws belongs to the built-in's realm, and a call gives the caller's realm back** ([task](docs/tasks/1530-an-error-a-built-in-throws-belongs-to-the-built-ins-realm.md)) | src/js/JsValue.cpp, include/litebird/js/JsOps.hpp | [phase 1530](docs/phases/1530-a-call-runs-in-the-realm-of-the-function-it-calls.md), [finding 1530](docs/findings/1530-the-realm-a-call-ran-in-was-whichever-ran-last.md) | 4 test262 tests in the graded set gained (15,639 → 15,643), 0 lost: a built-in never made its own realm current, and a script function's was never given back |
| | | | |
| **A native called from another realm runs in the caller's realm** ([task](docs/tasks/1530-a-native-called-from-another-realm-runs-in-the-callers.md)) | src/js/JsValue.cpp | | the page's `JSON.parse` and `Object.assign` throw the frame's error when a frame calls them, found and not fixed by Phase 1530; the other direction is fixed and measured |
| | | | |
| ~~**A private name minted in another realm is the same slot**~~ **Done in Phase 1490** ([phase](docs/phases/1490-private-brand-is-not-shared-between-realms.md)) ([task](docs/tasks/1490-a-private-name-minted-in-another-realm-is-the-same-slot.md)) | include/litebird/js/JsInterpreter.hpp | [phase 1490](docs/phases/1490-private-brand-is-not-shared-between-realms.md), [finding 1490](docs/findings/1490-the-serial-reset-in-every-realm-so-two-realms-minted-one-brand.md) | 10 test262 realm brand-check tests gained; each realm's first class minted serial 1, so two realms' `#m` were one slot and the brand check waved foreign instances through |
| | | | |
| ~~**A field named `get` or `set` before a generator did not parse**~~ **Done in Phase 1510** ([phase](docs/phases/1510-a-field-named-get-or-set-before-a-generator-parses.md)) ([task](docs/tasks/1510-a-field-named-get-or-set-before-a-generator-did-not-parse.md)) | src/js/JsParser.cpp | [phase 1510](docs/phases/1510-a-field-named-get-or-set-before-a-generator-parses.md), [finding 1510](docs/findings/1510-get-was-an-accessor-modifier-unless-a-name-followed.md) | 2 test262 grammar tests gained; `get` was taken as a getter modifier before `*`, which cannot start a ClassElementName, so the field name needs the line break ASI gives it |
| | | | |
| ~~**`apply` throws the caller's realm's TypeError**~~ **Done in Phase 1540** ([phase](docs/phases/1540-apply-and-call-throw-their-own-realms-typeerror.md)) ([task](docs/tasks/1540-apply-throws-the-callers-realms-typeerror.md)) | src/js/BuiltinsObject.cpp | [phase 1540](docs/phases/1540-apply-and-call-throw-their-own-realms-typeerror.md), [finding 1540](docs/findings/1540-the-current-realm-was-asked-for-the-error.md) | 2 test262 cross-realm apply tests gained (`built-ins/Function` 507/509); the installing realm's %TypeError.prototype% is captured at the call/apply definitions, as the stack setter captures its home |
| | | | |
| **Decorators did not parse at all** ([task](docs/tasks/1571-decorators-did-not-parse.md)) | src/js/JsParser.cpp, src/js/JsLexer.cpp, include/litebird/js/JsParser.hpp, include/litebird/js/JsLexer.hpp | [phase 1571](docs/phases/1571-decorator-syntax-parses.md), [finding 1571](docs/findings/1571-every-at-sign-was-an-invalid-token.md) | 20 test262 decorator syntax tests gained (15,645 → 15,665); the DecoratorList grammar parses and is retained on class/member nodes — evaluating the decorators is the class evaluator's follow-up |
| | | | |
| **Accessor fields did not parse** | src/js/JsParser.cpp | [phase 1603](docs/phases/1603-accessor-fields-desugar-in-the-parser.md), [finding 1603](docs/findings/1603-desugaring-in-the-parser-serves-both-evaluators.md) | 2 test262 grammar-field-accessor tests gained (15,667 → 15,669); `accessor name` desugars in the parser to a minted private backing field plus a synthesized get/set pair, so both evaluators see ordinary members |
| | | | |
| ~~**`Date.prototype.toTemporalInstant` did not exist**~~ **Done in Phase 1633** — with its Temporal slice (namespace, `Instant`, `epochNanoseconds`) installed by the Date builtins ([phase](docs/phases/1633-date-prototype-totemporalinstant-returns-a-temporal-instant.md), [finding](docs/findings/1633-a-slot-is-the-brand.md)) ([task](docs/tasks/1633-date-prototype-totemporalinstant-did-not-exist.md)) | src/js/BuiltinsDate.cpp | [phase 1633](docs/phases/1633-date-prototype-totemporalinstant-returns-a-temporal-instant.md), [finding 1633](docs/findings/1633-a-slot-is-the-brand.md) | 8 test262 `toTemporalInstant` tests gained (`built-ins/Date` 610/610); graded unchanged (15,669/15,686) |
