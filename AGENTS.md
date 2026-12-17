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
   moment, as it is.
   - **`do not merge: …`** #N is taken as it is, by the watch that is on
     or by the next. Push nothing more to it, not an empty commit "to start
     CI" either, and do not merge `main` into it, however far `main` has
     moved. **If you find a fault in it after that, take it back before you
     push**: `gh pr ready N --undo`, and `WIP:` in front of its title
     again. Wait with `python3 tools/ci/check_pr.py landed N`, which looks
     for up to four minutes and says one of five things:
     - it has landed: tell the person, and end the turn. Your next task
       begins with their Continue;
     - it is yours again, and what the landing session wrote about it. Do
       what that says, push, and wait here again. **When the line says the
       conflict is in documents only**: merge `main`, resolve it as the
       line says, and push the merge **without** `[skip ci]`;
     - a note that is no return: read it, answer in #N, run it again;
     - nothing yet: run it again, **while a watch is on and for an hour
       after one has ended**: the next often begins within minutes. You
       do not report and end the turn while a watch can still send #N
       back: nothing wakes you (the person, 11 December);
     - no watch has been on for an hour: end the turn and tell the person.
       **When they write to you again, whatever they write, begin with
       `python3 tools/ci/check_pr.py`**: it says what was written about
       #N meanwhile.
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
   - **two landing sessions since 8 December 2026: Lander, and Junco,
     which lands and changes nothing.** `Junco: #N is yours again (head
     abc1234): why` sends yours back as Lander's line does. One watch
     holds `main` at a time, the one the status comment names. What
     needs a judgement (a rule, a tool, a row, whether the browser is
     the one that deviates, `made main worse`) Junco puts to Lander
     (`Junco: for Lander: #N …`) and #N waits; Lander supervises.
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

A figure that is derived stays derived. `unit_suites` is in the ledger with a
`"derived"` marker, not a number, because `tools/ci/check_numbers.py` counts it
from the tree and lists it in `LANDING_SESSIONS`. It is tempting to replace
that marker with the count you just measured -- it reads like a gap being
filled -- but the number is stale the moment another pull request adds a suite,
and the ledger is then claiming a measurement nobody made. Phase 884 did this
and the tree had already moved from 855 to 874 by the time it landed.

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
  before it. A suite that measures time gives itself room in the sanitizer
  build (`#if defined(__SANITIZE_ADDRESS__)`), and a check that measures
  time is given the machine to itself once before it fails. A new check of
  the sanitizer build goes into the part of `make asan-core` it belongs
  with, and `tools/ci/check_ci_parts.py` fails a part that no job runs. What
  a run takes depends on the machine by a factor of two: read
  `python3 tools/ci/run_report.py N --times` for several runs before you
  change anything.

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
  anything. Nothing reads your tree before it merges — `check_pr.py merge
  N` asks GitHub, which knows only the pushed commit — so a tree that
  does not hold what CI tested signs nothing.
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
| **Pixels are measured since Phase 120** ([task](docs/tasks/pixels-are-measured-since-phase-120.md)) | | | |
| | | | |
| **Reftest pairs from web-platform-tests are graded by pixel agreement since Phase 714** ([task](docs/tasks/714-the-vendored-reftest-pairs-are-triaged-by-hand.md)) | | | |
| | | | |
| **An absolutely positioned box among text: an inline one is never painted, a block one breaks its line** ([task](docs/tasks/873-an-absolutely-positioned-box-among-text.md)) | | | |
| | | | |
| **An open `dialog` is one pixel taller than the browser** ([task](docs/tasks/1070-an-open-dialog-is-one-pixel-taller-than-the-browser.md)) | | | |
| | | | |
| **A declaration list, parsed and serialised by three implementations** ([task](docs/tasks/847-a-declaration-list-parsed-and-serialised.md)) | | | |
| | | | |
| **A stylesheet's rule list, inserted, deleted and read by three implementations** ([task](docs/tasks/853-a-stylesheet-s-rule-list-inserted-and-deleted.md)) | | | |
| | | | |
| **A misplaced `@import` throws the wrong error** ([task](docs/tasks/853-a-misplaced-import-throws-the-wrong-error.md)) | | | |
| | | | |
| **A group rule is serialised on one line** ([task](docs/tasks/853-a-group-rule-is-serialised-on-one-line.md)) | | | |
| | | | |
| **An attribute selector keeps its source quotes** ([task](docs/tasks/853-an-attribute-selector-keeps-its-source-quotes.md)) | | | |
| | | | |
| **A Range, named by two boundary points, by three implementations** ([task](docs/tasks/859-a-range-named-by-two-boundary-points.md)) | | | |
| | | | |
| **A walk of a tree, two objects, by three implementations** ([task](docs/tasks/881-a-walk-of-a-tree-two-objects.md)) | | | |
| | | | |
| **A selection, its anchor and its focus, by three implementations** ([task](docs/tasks/894-a-selection-its-anchor-and-its-focus.md)) | | | |
| | | | |
| **The objects a tree hands out, by three implementations** ([task](docs/tasks/913-the-objects-a-tree-hands-out.md)) | | | |
| | | | |
| **A dispatch, its three phases and its listeners, by three implementations** ([task](docs/tasks/925-a-dispatch-its-phases-and-its-listeners.md)) | | | |
| | | | |
| **A form's state, its validity and its data, by three implementations** ([task](docs/tasks/945-a-forms-state-its-validity-and-its-data.md)) | | | |
| | | | |
| **When a DOM call throws, and with what, by three implementations** ([task](docs/tasks/969-when-a-dom-call-throws.md)) | | | |
| | | | |
| **One declaration, every door it can be written at, by three implementations** ([task](docs/tasks/973-one-declaration-every-door.md)) | | | |
| | | | |
| | | | |
| **A string is not serialised canonically** ([task](docs/tasks/847-a-string-is-not-serialised-canonically.md)) | | | |
| | | | |
| **`calc()` terms keep the order they were written** ([task](docs/tasks/847-calc-terms-keep-their-written-order.md)) | | | |
| | | | |
| **A style declaration's API, written and read back by three implementations** ([task](docs/tasks/814-a-style-declarations-api.md)) | | | |
| | | | |
| **`transition` is a list of layers, and reads back from them** ([task](docs/tasks/962-a-transition-sets-four-longhands-not-five.md)) | Phase 1065: a `transition` of many layers, the five longhands recomposed into the shorthand, computed times in seconds and easings canonical, the grammar per CSS Transitions 1 §2; 1,549 graded browser answers, nothing lost | | |
| | | | |
| ~~**The `font` shorthand sets six longhands where both references set nineteen**~~ **Done in Phase 1173** — all nineteen, handed out in the browser's order, the twelve it does not spell reset since Phase 1032 ([phase](docs/phases/1173-the-font-shorthand-hands-its-nineteen-out-in-the-browsers-order.md), [finding](docs/findings/1173-the-order-was-the-engine-s-own.md)) ([task](docs/tasks/814-font-sets-six-longhands-not-nineteen.md)) | | | |
| | | | |
| **A computed-style differential: the same declarations, read back by three implementations** ([task](docs/tasks/806-a-computed-style-differential.md)) | | | |
| | | | |
| **The `background` read after a later `background-color` shows only the colour** ([task](docs/tasks/910-a-background-read-after-a-later-colour-shows-only-the-colour.md)) | `src/js/DomStyleBindings.cpp` | [phase 1000](docs/phases/1000-a-computed-background-composes-every-longhand.md), [finding 1000](docs/findings/1000-the-six-answers-a-computed-background-gave-short.md) | answered: every longhand composed, lists cut to the image count, and a cut list computes like one value; 873 answers the base got wrong now agree with Chromium 158 and 0 it got right disagree |
| | | | |
| **`all` resets nothing** — it resets every property it covers since Phase 817, in the cascade and in the read-back path both ([task](docs/tasks/806-all-resets-nothing.md)) | | | |
| | | | |
| **`all: revert` and `all: unset` leave an earlier `font-size`, `color` or `background-color` of the same rule drawn** ([task](docs/tasks/861-all-revert-and-all-unset-leave-an-earlier-declaration-drawn.md)) | | | |
| | | | |
| **`all: revert` drops what the user-agent sheet sets, except `display`** ([task](docs/tasks/861-all-revert-drops-what-the-user-agent-sheet-sets.md)) | | | |
| | | | |
| **Layout has a user-agent sheet of its own: a list has no marker and no indent, a `form` is inline, an `hr` is nothing** ([task](docs/tasks/873-layout-has-a-user-agent-sheet-of-its-own.md)) | | | |
| | | | |
| **A `calc()` in a declaration is echoed as written where the references write its canonical form** ([phase](docs/phases/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.md), [finding](docs/findings/1142-a-product-term-was-not-parenthesized.md)) ([task](docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md)) | | | |
| | | | |
| **The reference-engine diff found four layout defects; `flex-grow` is a weight since Phase 710, `grid-auto-rows` reaches the implicit rows since Phase 712 and the table's UA spacing since Phase 709, a grid span since Phases 723 and 739, and explicit empty rows since Phase 758; named grid lines and implicit grid columns remain open** ([task](docs/tasks/704-the-reference-engine-laid-out-differently.md)) | | | |
| | | | |
| **Paint order is Appendix E since Phase 135** ([task](docs/tasks/paint-order-is-appendix-e-since-phase-135.md)) | | | |
| | | | |
| **HTTP authentication is whole except for the parts that need a prompt or a proxy.** ([task](docs/tasks/http-authentication-is-whole-except-for-the-parts-that-need.md)) | | | |
| | | | |
| **`FormData` bodies reach the wire as `multipart/form-data` since Phase 488** ([task](docs/tasks/formdata-bodies-reach-the-wire-as-multipart-form-data-since.md)) | | | |
| | | | |
| **General ES-module semantics and transferable messaging remain open; a transferred `MessagePort` crosses agents and a failed read is `messageerror` since Phase 824** ([task](docs/tasks/general-es-module-semantics-and-transferable-messaging.md)) ([phase](docs/phases/824-transferred-messageports-cross-agents.md), [finding](docs/findings/824-a-port-rides-the-packet.md)) | | | |
| | | | |
| **The exception a `DOMException` is made in is the receiver's realm** ([task](docs/tasks/the-exception-a-domexception-is-made-in-is-the-receivers.md)) | | | |
| | | | |
| **`TextDecoder` and `TextEncoder` reach script, and the decoder reads in pieces since Phase 163.** ([task](docs/tasks/textdecoder-and-textencoder-reach-script-and-the-decoder.md)) | | | |
| | | | |
| **Array destructuring reads the places since Phase 137** ([task](docs/tasks/array-destructuring-reads-the-places-since-phase-137.md)) | | | |
| | | | |
| **A global declaration is a property of the global object, and now has a descriptor, since Phase 199** ([task](docs/tasks/a-global-declaration-is-a-property-of-the-global-object-and.md)) | | | |
| | | | |
| **The refused `delete` and its message are done since Phase 123** ([task](docs/tasks/the-refused-delete-and-its-message-are-done-since-phase-123.md)) — done in [Phase 1094](docs/phases/1094-a-refused-delete-names-its-object.md): a string's characters were not refused at all, an array helper named "object", and `defineProperty` past a read-only length said a sentence no engine says | | | |
| | | | |
| **An array method no longer copies its receiver, since Phase 129** ([task](docs/tasks/an-array-method-no-longer-copies-its-receiver-since-phase.md)) | | | |
| | | | |
| **An array's places are not counted by the collector's threshold** ([task](docs/tasks/1051-an-array-s-places-are-not-counted-by-the-collector.md)) | | | |
| | | | |
| **`Array.fromAsync` reads its source lazily** ([task](docs/tasks/1103-array-fromasync-reads-its-source-lazily.md)) | | | |
| | | | |
| **`AggregateError` exists since Phase 285** ([task](docs/tasks/aggregateerror-exists-since-phase-285.md)) | | | |
| | | | |
| **A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** ([task](docs/tasks/a-definition-names-the-function-it-makes-and-a-spread-of-a.md)) | | | |
| | | | |
| **What a function is, in small** ([task](docs/tasks/what-a-function-is-in-small.md)) | | | |
| | | | |
| **A `JSON.parse` reviver is told the text it read, since Phase 405** ([task](docs/tasks/a-json-parse-reviver-is-told-the-text-it-read-since-phase.md)) | | | |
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
| **Date's GMT and UTC names denote the same function since Phase 566** ([task](docs/tasks/dates-gmt-and-utc-names-denote-the-same-function-since.md)) | | | |
| | | | |
| **The legacy Date year setter exists since Phase 576** ([task](docs/tasks/the-legacy-date-year-setter-exists-since-phase-576.md)) | | | |
| | | | |
| | | | |
| **Annex B's legacy `RegExp` statics and `compile` since Phase 1077** ([task](docs/tasks/1077-the-legacy-regexp-statics-and-compile.md)) | | | |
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
| **The default constructor of a subclass no longer iterates its arguments** ([task](docs/tasks/the-default-constructor-of-a-subclass-no-longer-iterates.md)) | | | |
| | | | |
| **`Object.values` and `Object.entries` are told a key is still there** ([task](docs/tasks/716-object-values-and-entries-are-told-a-key-is-still-there.md)) | | | |
| | | | |
| **An Error made without a message has no own `message` property** ([task](docs/tasks/730-an-error-made-without-a-message-has-no-own.md)) | | | |
| | | | |
| **A duplicate lexical declaration is a SyntaxError, since Phase 747** ([task](docs/tasks/747-a-duplicate-lexical-declaration-is-a-syntax-error.md)) | | | |
| | | | |
| **A `delete` of a super property is a ReferenceError, since Phase 772** ([task](docs/tasks/772-a-delete-of-a-super-property-is-a-reference-error.md)) | | | |
| | | | |
| **What an iterator still is not** ([task](docs/tasks/what-an-iterator-still-is-not.md)) | | | |
| | | | |
| **`Reflect.ownKeys` and `Object.getOwnPropertyDescriptors` leave out `Symbol.species` on `Promise`, `Array`, `RegExp`, `Map` and `Set`** ([task](docs/tasks/1101-reflect-ownkeys-leaves-out-symbol-species.md)) — done in [Phase 1131](docs/phases/1131-reflect-ownkeys-lists-the-symbol-keys-of-a-native-function.md): the list asked the property cell for the symbols, and a native function keeps its properties loose until a cell is made, so the five constructors listed no symbol key at all | | | |
| | | | |
| **What the DOM corpus cannot ask** ([task](docs/tasks/what-the-dom-corpus-cannot-ask.md)) | | | |
| | | | |
| **XML serialization writes `xmlns=""` when it means something, since Phase 360** ([task](docs/tasks/xml-serialization-writes-xmlns-when-it-means-something.md)) | | | |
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
| **A generated box is always an inline run: `display: block`, a height, a vertical margin and `clear` do nothing on `::before` and `::after`, and a clearfix does not contain its floats** ([task](docs/tasks/972-a-generated-box-is-always-an-inline-run.md)) | | | |
| | | | |
| **The computed `content` of an element is its text as written: a list of strings is not one string, `attr()` is not the attribute's text, `none` is not `normal`; and a `content` that is none is kept** ([task](docs/tasks/972-the-computed-content-of-an-element-is-its-text-as-written.md)) | | | |
| | | | |
| **An inline element that is a flex item has no rectangle: `getBoundingClientRect` is empty, `offsetWidth` is 0 and the computed `display` is `inline`, for a `span` or an `a` in a flex container** ([task](docs/tasks/980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)) | | | |
| | | | |
| **Twelve of the sixteen composite operations of a canvas do not paint what the browser paints: eight paint as `source-over`, three paint something else, and `destination-over` is one off in one channel** ([task](docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md)) | | | |
| | | | |
| **The tree a rule comes from, after Phase 909: `:host-context()` is painted over the document's rule, an inline `!important` over the tree's, a host inside a shadow tree is not styled by its own tree, a `::slotted()` rule paints nothing, and `:host(.c) span` loses to `span`** ([task](docs/tasks/999-the-tree-a-rule-comes-from-what-phase-909-left.md)) | | | |
| | | | |
| **What is painted and what `getComputedStyle` says disagree about cascade layers, `revert-layer` and `revert`: each is right where the other is wrong** ([task](docs/tasks/999-what-is-painted-and-what-getcomputedstyle-says-disagree-about-layers.md)) | | | |
| | | | |
| **A canvas pixel that a shape covers in part is not what the browser reads back: 240 of 450, and `fillRect(0.5, 0.5, 4, 4)` leaves its corner pixel clear** ([task](docs/tasks/999-a-canvas-pixel-that-a-shape-covers-in-part.md)) | | | |
| | | | |
| **The rest of `mask`'s longhands are not properties here, so a layer's position, size, boxes, operator and mode are parsed and dropped, and `mask-border-*` is not reset** ([task](docs/tasks/1100-the-rest-of-masks-longhands.md)) | | | |
| | | | |
| **The canvas interfaces keep their members on the object: `CanvasRenderingContext2D.prototype` has 2 own names where the browser has 75, and `CanvasGradient`, `CanvasPattern`, `BroadcastChannel` and `SharedWorker` are not defined** ([task](docs/tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)) | | | |
| | | | |
| **A block canvas is placed beside its predecessor** ([task](docs/tasks/1117-a-block-canvas-is-placed-beside-its-predecessor.md)) | | | |
| | | | |
| **An `init…Event` that throws has already changed the event: `initMessageEvent` sets six fields before it converts `ports`, so a page that catches the browser's `TypeError` keeps a different event; the same order is unchecked in `initUIEvent` and `initMouseEvent`, which also take no arguments at all** ([task](docs/tasks/1061-an-init-event-converts-its-arguments-before-it-touches-the-event.md)) | | | |
| | | | |
| **A `MessageEvent`'s `ports` is an array a page may write to: the browser's is frozen (`e.ports.push`, an index write and `length = 0` all throw there); the constructor converts neither `ports` nor `source`; the window of a frame — removed from the document, or whose realm has ended — is refused as `source`; an iterable given as `ports` with no end stops the engine; a member asked of a receiver that is not its interface answers where the browser throws, a saved getter refuses an event whose prototype a page took away, or a frame's** ([task](docs/tasks/1076-the-ports-of-a-messageevent-is-a-frozen-array.md)) | | | |
| | | | |
| **HTML canvas restore rewrites translucent colours and author-defined shadows** ([task](docs/tasks/1043-html-restore-rewrites-colours-and-own-shadows.md)) | | | |
| | | | |
| **Offscreen restore leaves stale colour, width and composite mirrors** ([task](docs/tasks/1043-offscreen-colour-mirrors-remain-stale.md)) | | | |
| | | | |
| **Since Phase 991 the rectangle of an inline box that has padding and is broken over two lines begins left of its line: `getBoundingClientRect()` of a `span` with `padding: 3px` around a box, a `<br>` and a box is 3 further left and 6 wider than in the browser** ([task](docs/tasks/1009-a-padded-inline-box-broken-over-two-lines.md)) | | | |
| | | | |
| **An image given one dimension does not take the other from its picture: `<img width="30">` of a picture 40 by 20 is 30 by 20 where the browser has 30 by 15; `naturalWidth` and `naturalHeight` are 0; its computed `width` and `height` are `auto`; and a block image with `auto` margins is not centred** ([task](docs/tasks/1026-an-image-given-one-dimension-does-not-take-the-other-from-its-picture.md)) | | | |
| | | | |
| **A float that comes after text on its line stands a line down and the text after it wraps, and since Phase 940 that reaches a floated `span`, link or inline-block too; an absolutely positioned element with no offsets stands at the start of its line** ([task](docs/tasks/957-a-float-after-text-on-its-line-stands-a-line-down.md)) | | | |
| | | | |
| **In an `rtl` container a table, a flex container and an absolutely positioned box with no inset stand at the left, and a block with `margin-inline-start` stands where one with `margin-left` does** ([task](docs/tasks/947-in-an-rtl-container-a-table-a-flex-container-and-a-box-with-no-inset-stand-at-the-left.md)) | | | |
| | | | |
| ~~**A multi-layer `background` keeps its relative urls, and a `border-image` shorthand is not read back in full**~~ **Done in Phase 1059** ([phase](docs/phases/1059-a-layered-background-and-a-border-image-read-back.md), [finding](docs/findings/1059-what-a-layered-background-and-a-border-image-read-back.md)) ([task](docs/tasks/963-a-layered-background-and-a-border-image-keep-their-text.md)) | | | |
| | | | |
| **An invalid `background` declaration the cascade keeps is echoed by the computed value, where both references drop it** ([task](docs/tasks/1059-an-invalid-background-declaration-is-echoed.md)) | | | |
| | | | |
| **Images are sampled bilinearly since Phase 382, and the two properties that choose it exist; since Phase 885 a footprint wider than the 64-tile-pixel bound takes a mip level, for `drawImage` and patterns alike, and a parallelogram-aware sampler for a shear's box remains open.** ([task](docs/tasks/images-are-sampled-bilinearly-since-phase-382-and-the-two.md)) | | | |
| | | | |
| **Canvas `filter` exists since Phase 406** ([task](docs/tasks/canvas-filter-exists-since-phase-406.md)) | | | |
| | | | |
| **Canvas text styles exist since Phase 417; since Phase 717 an `ex` is the font's measured x-height in both length parsers and `textRendering`'s `optimizeSpeed` unkerns when `fontKerning` is `auto`; `fontStretch`/`fontVariantCaps` still select no face, and ligature spacing and the ligature half of `optimizeSpeed` wait on a shaper parameter.** ([task](docs/tasks/canvas-text-styles-exist-since-phase-417.md)) | | | |
| | | | |
| **`Path2D` exists since Phase 426** ([task](docs/tasks/path2d-exists-since-phase-426.md)) | | | |
| | | | |
| **A `Path2D` preserves all four `roundRect` radii since Phase 443** ([task](docs/tasks/a-path2d-preserves-all-four-roundrect-radii-since-phase-443.md)) | | | |
| | | | |
| **`roundRect` preserves elliptical corner radii since Phase 454** ([task](docs/tasks/roundrect-preserves-elliptical-corner-radii-since-phase-454.md)) | | | |
| | | | |
| **Canvas shadows exist since Phase 391; since Phase 677 the capture keeps off-canvas pixels and the blur buffer is the capture's bounding box plus the blur's reach; since Phase 693 the filter reads the same off-canvas sources over a plane covering canvas and every source band.** ([task](docs/tasks/canvas-shadows-exist-since-phase-391.md)) | | | |
| | | | |
| **Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs, and WebGL 1/2 — measured by CI oracle since Phase 229** ([task](docs/tasks/audio-video-htmlmediaelement-mediasource-web-audio.md)) | | | |
| | | | |
| **The tree-walker's per-iteration cost is measured since Phase 204** ([task](docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md)) | | | |
| | | | |
| **A page's cost is measured beside Chromium since Phase 1030** ([task](docs/tasks/1030-a-page-s-cost-is-measured-beside-chromium.md)) | | | |
| | | | |
| **The bytecode VM has a differential oracle since Phase 259** ([task](docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md)) | | | |
| | | | |
| **`::before` and `::after` generate since Phase 215** ([task](docs/tasks/before-and-after-generate-since-phase-215.md)) | | | |
| | | | |
| **The geometry a script reads disagrees with the painted layout.** ([task](docs/tasks/the-geometry-a-script-reads-disagrees-with-the-painted.md)) | | | |
| | | | |
| **`<dialog>` gets its UA box and centring since Phase 223** ([task](docs/tasks/dialog-gets-its-ua-box-and-centring-since-phase-223.md)) | | | |
| | | | |
| **A shadow tree's `:host` rules do not reach the host element's own style** ([task](docs/tasks/799-a-shadow-trees-host-rules-do-not-reach-the-host-elements-own-style.md)) | | | |
| | | | |
| **A generated box's used size is not answered for a flex item that grows, a vertical writing mode or a legacy display keyword** ([task](docs/tasks/930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md)) | | | |
| | | | |
| **`getComputedStyle` answers the element's own style for `::first-line` and every other pseudo-element** ([task](docs/tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md)) | | | |
| | | | |
| **The engine reads at most 256 stylesheets: a page with more has no rule, and no generated box, after the 256th** ([task](docs/tasks/990-the-engine-reads-at-most-256-stylesheets.md)) | | | |
| | | | |
| **An inline generated box takes no padding, border or margin: it is laid out as its text alone** ([task](docs/tasks/990-an-inline-generated-box-takes-no-padding-border-or-margin.md)) | | | |
| | | | |
| **A generated box's text is not joined to the text after it when a line breaks** ([task](docs/tasks/1106-a-generated-boxs-text-is-not-joined-to-the-text-after-it.md)) | | | |
| | | | |
| **An `inline-flex` or `inline-grid` box is laid out as a block-level box: it is as wide as its containing block** ([task](docs/tasks/990-an-inline-flex-or-inline-grid-box-is-laid-out-as-a-block-level-box.md)) | | | |
| | | | |
| **A flex item's block child is laid out at the flex container's width, and a float in an item is not contained in its height** ([task](docs/tasks/990-a-flex-items-block-child-is-as-wide-as-the-flex-container.md)) | | | |
| | | | |
| **A grid item's block child is laid out at its shrink-to-fit width: a percentage width is resolved against it** ([task](docs/tasks/990-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.md)) | | | |
| | | | |
| **`font: inherit` on a `button` is not applied by the layout: the user-agent font stays** ([task](docs/tasks/990-font-inherit-on-a-button-is-not-applied-by-the-layout.md)) | | | |
| | | | |
| **The layout does not read `writing-mode`: a `vertical-rl` block is laid out as a horizontal one** ([task](docs/tasks/990-the-layout-does-not-read-writing-mode.md)) | | | |
| | | | |
| **A word that does not fit beside a float stays on the float's line** ([task](docs/tasks/990-a-word-that-does-not-fit-beside-a-float-stays-on-its-line.md)) | | | |
| | | | |
| **A float inside an inline box is not laid out** ([task](docs/tasks/990-a-float-inside-an-inline-box-is-not-laid-out.md)) | | | |
| | | | |
| **The widest word is estimated at 0.55em a character, so a min-content width is narrower than the word** ([task](docs/tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md)) | | | |
| | | | |
| **An inline generated box collapses the text that `white-space: pre` keeps** ([task](docs/tasks/990-an-inline-generated-box-collapses-white-space-pre-text.md)) | | | |
| | | | |
| **A generated box's used size is not answered for `counter()`, `counters()`, `open-quote` or `var()` content, nor for `pre-line` text** ([task](docs/tasks/990-a-generated-boxs-used-size-is-not-answered-for-counter-content.md)) | | | |
| | | | |
| ~~**A block box that holds inline content takes no `min-height`, `max-height` or `box-sizing: border-box` height**~~ **Done in Phase 1171** ([phase](docs/phases/1171-a-block-box-of-inline-content-takes-no-min-or-max-height.md), [finding](docs/findings/1171-a-block-box-of-inline-content-takes-no-min-or-max-height.md)) ([task](docs/tasks/990-a-block-box-of-inline-content-takes-no-min-or-max-height.md)) | | | |
| | | | |
| **A grid container lays its raw text out at `line-height: normal`** ([task](docs/tasks/990-a-flex-or-grid-container-lays-raw-text-out-at-line-height-normal.md)) | | | |
| | | | |
| **An inline box's rectangle is as tall as its line-height, where Chromium 158 gives the font's own height** ([task](docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md)) | | | |
| | | | |
| **A real inline element's `url()` background picture is not painted** ([task](docs/tasks/1106-a-real-inline-elements-url-picture-is-not-painted.md)) | | | |
| | | | |
| **An inline box's background colour is painted over its line box, and a gradient on it is not painted** ([task](docs/tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md)) | | | |
| | | | |
| **A generated box that has a transform paints no picture** ([task](docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md)) | | | |
| | | | |
| **A line box that holds an atomic inline is taller than Chromium's: the strut's descent is the font's own** ([task](docs/tasks/990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md)) | | | |
| | | | |
| **A table wraps a block-level child and its raw text in one anonymous cell** ([task](docs/tasks/990-a-table-wraps-a-block-child-and-text-in-one-cell.md)) | | | |
| | | | |
| ~~**A table cell's 1px padding is answered by `getComputedStyle` and not laid out**~~ **Done in Phase 1112** ([phase](docs/phases/1112-table-cell-padding.md), [finding](docs/findings/1112-table-cell-padding.md)) ([task](docs/tasks/990-a-table-cells-1px-padding-is-answered-and-not-laid-out.md)) | | | |
| | | | |
| **A feature of the block size in a container query is not evaluated, even on a `size` container** ([task](docs/tasks/876-a-block-size-feature-in-a-container-query.md)) | | | |
| | | | |
| **Layout and paint find a query container by its id or its `style` attribute only, and `getComputedStyle` reads a container query another way** ([task](docs/tasks/861-a-query-container-is-found-by-its-id-only.md)) | | | |
| | | | |
| ~~**A media feature a browser knows and this engine does not is false: `resolution`, `aspect-ratio`, `scripting`, a bare `(width)`, `or`, a nested condition**~~ **No longer so: Phase 870 is reverted (#923)** ([task](docs/tasks/915-a-media-feature-this-engine-does-not-know-is-false.md)) | | | |
| | | | |
| **A media query that does not parse matches: `screen and`, `not not screen`, `screen screen`** ([task](docs/tasks/915-a-malformed-media-query-matches.md)) | | | |
| | | | |
| ~~**`getComputedStyle` does not apply a `:host` rule to the host**~~ **Done in Phase 1018** ([phase](docs/phases/1018-getcomputedstyle-applies-a-host-rule-to-the-host.md), [finding](docs/findings/1018-the-host-rule-was-dropped-before-any-cascade-could-see-it.md), the row struck by [#1018](https://github.com/kb019063-hue/jarvis-worker/pull/1018)) ([task](docs/tasks/923-getcomputedstyle-does-not-apply-a-host-rule-to-the-host.md)) | | | |
| | | | |
| ~~**The rest of the host cascade: `:host-context(…)` matches no host and `:host:has(…)` styles the host where this engine matches nothing**~~ **Done in Phase 1133** ([phase](docs/phases/1133-host-context-and-host-has-follow-the-browser.md), [finding](docs/findings/1133-a-host-question-names-the-host-through-its-wrappers.md)); **`&:host` in the tree's sheet drops the rule** — open ([task](docs/tasks/1018-the-rest-of-the-host-cascade.md)) | | | |
| | | | |
| **An image takes no margin, and a percentage in its width is dropped** ([task](docs/tasks/898-an-image-takes-no-margin-and-no-percentage-width.md)) | | | |
| | | | |
| **`matchMedia` and a sheet's `media` attribute honour `not` and `only` since Phase 949, an unknown media type matches nothing (`not bogus` matches) and an unknown or malformed feature cannot match — the landing session's keep-true tables kept, a query that ends inside a parenthesis closed where the text ends, and the window the evaluator asks is the page's own viewport.** ([task](docs/tasks/868-matchmedia-and-a-sheets-media-drop-not.md)) | | | |
| | | | |
| **Adjacent Latin composition asks the font (Phase 234, finding 238).** ([task](docs/tasks/adjacent-latin-composition-asks-the-font-phase-234-finding.md)) | | | |
| | | | |
| **WOFF2 and CFF webfonts remain unsupported (Phase 652)** ([task](docs/tasks/652-woff2-and-cff-webfonts.md)) **CFF/OTTO outlines reach the glyph pipeline (Phase 995)** ([phase](docs/phases/995-cff-otto-webfonts.md), [finding](docs/findings/995-cff-sources-were-never-loaded.md)); **CID-keyed CFF outlines reach the glyph pipeline (Phase 1042)** ([phase](docs/phases/1042-cid-cff-webfonts.md), [finding](docs/findings/1042-cid-sources-were-never-loaded.md)); **CFF2-variable outlines reach the glyph pipeline (Phase 1097)** ([phase](docs/phases/1097-cff2-webfonts.md), [finding](docs/findings/1097-cff2-sources-were-never-loaded.md)); CFF2 instancing and metadata presentation remain open | | | |
| | | | |
| **General font-family character and cluster fallback (Phase 656)** ([task](docs/tasks/656-general-family-list-fallback.md)) | | | |
| | | | |
| **Danda loses paragraph context at word and digit boundaries** ([task](docs/tasks/927-danda-loses-paragraph-context.md)) | | | |
| | | | |
| **A frame's window does not follow its box: sized by CSS, hidden or resized it is 300 by 150, and its `device-width` is its own width** ([task](docs/tasks/a-frames-window-does-not-follow-its-box.md)) | | | |
| | | | |
| **`getComputedStyle` answers for an element of a document that has no window, where the browser gives the empty string** ([task](docs/tasks/a-document-without-a-window-has-computed-styles.md)) | | | |
| | | | |
| **A removed frame's retained document and elements lose their accessors** ([task](docs/tasks/1111-a-removed-frames-document-loses-its-accessors.md)) | | | |
| | | | |
| **A page's callbacks are cut after 100,000 without a word: a page that waits 240 ms by asking the clock in zero timeouts never gets there** ([task](docs/tasks/a-pages-callbacks-are-cut-after-100000-without-a-word.md)) | | | |
| | | | |
| **A template's content has its own windowless document and an image in a windowless document never loads since Phase 1118; `img.complete` is still `false` in a page that a script runs** ([phase](docs/phases/1118-a-templates-content-has-its-own-document.md), [finding](docs/findings/1118-the-html-parser-never-gave-a-templates-content-its-document.md)) ([task](docs/tasks/1116-a-templates-content-has-the-pages-document.md)) | | | |
| | | | |
| **A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`, `mask-image` or a paused animation is painted as if the rule were not there** ([task](docs/tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)) | | | |
| | | | |
| ~~**A table row with no cell takes the border spacing above and below it**~~ **Done in Phase 1126** ([phase](docs/phases/1126-a-table-row-with-no-cell-takes-no-border-spacing.md), [finding](docs/findings/1126-a-row-with-no-cell-still-stepped-y-cursor-by-border-spacing.md)) ([task](docs/tasks/1124-a-table-row-with-no-cell-takes-the-border-spacing.md)) | | | |
| | | | |
| ~~**A `mask-image` that is no image is kept as it was written**~~ **Done in Phase 1136** ([phase](docs/phases/1136-a-mask-image-that-is-no-image-is-refused.md), [finding](docs/findings/1136-a-mask-image-that-is-no-image-is-refused.md)) ([task](docs/tasks/1125-a-mask-image-that-is-no-image-is-kept.md)) | | | |
| | | | |
| ~~**`-webkit-mask` is not known as the other name of `mask`**~~ **Done in Phase 1134** ([phase](docs/phases/1134-webkit-mask-is-the-other-name-of-mask.md), [finding](docs/findings/1134-an-alias-is-the-property-it-names.md)) ([task](docs/tasks/1125-webkit-mask-is-not-known-as-masks-other-name.md)) | | | |
| | | | |
| **A `mask` of more layers than its `mask-image` has: the attribute writes the two longhands, and a copy made from it reads `mask` as empty** ([task](docs/tasks/1125-a-copy-made-from-the-attribute-forgets-that-mask-was-written.md)) | | | |
| | | | |
| ~~**A sheet that a script changes is not laid out again**~~ **Done in Phase 1143** ([phase](docs/phases/1143-cssom-layout-invalidation.md), [finding](docs/findings/1143-cssom-layout-invalidation.md)) ([task](docs/tasks/1140-a-sheet-that-a-script-changes-is-not-laid-out-again.md)) | | | |
| | | | |
| ~~**Fifteen pseudo-classes the script matcher does not know**~~ **Done in Phase 1141** ([phase](docs/phases/1141-fifteen-pseudo-classes-in-selectors-and-cascade.md), [finding](docs/findings/1141-fifteen-pseudo-classes-were-absent-from-the-script-matcher.md)) ([task](docs/tasks/1140-fifteen-pseudo-classes-the-script-matcher-does-not-know.md)) | | | |
| | | | |
| ~~**The layout applies no logical margin or padding**~~ **Done in Phase 1150** ([phase](docs/phases/1150-the-layout-applies-no-logical-margin-or-padding.md), [finding](docs/findings/1150-a-logical-margin-or-padding-was-computed-and-never-moved.md)) ([task](docs/tasks/1140-the-layout-applies-no-logical-margin-or-padding.md)) | | | |
| | | | |
| ~~**An absolutely positioned box keeps its float**~~ **Done in Phase 1156** ([phase](docs/phases/1156-an-absolutely-positioned-box-has-no-float.md), [finding](docs/findings/1156-an-absolutely-positioned-box-kept-its-float.md)) ([task](docs/tasks/1151-an-absolutely-positioned-box-keeps-its-float.md)) | | | |
| | | | |
| **A `position: relative` floated or inline box is not moved by `left` and `top`** ([task](docs/tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md)) | | | |
| | | | |
| **A float, a box with `overflow` other than `visible` and an inline-block grow to their lowest float although they have a height of their own** ([task](docs/tasks/1156-a-box-with-a-height-of-its-own-grows-to-its-lowest-float.md)) | | | |
| | | | |
| **A line is only as high as the inline-flex or inline-grid on it** ([task](docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md)) | | | |
| | | | |
| ~~**White space alone that `white-space: pre` keeps is a flex or grid item**~~ **Done in Phase 1157** ([phase](docs/phases/1157-white-space-in-flex-and-grid-containers.md), [finding](docs/findings/1157-preserved-whitespace-became-a-flex-or-grid-item.md)) ([task](docs/tasks/1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item.md)) | | | |
| | | | |
| **A layered `background`'s computed position is out of order, and a one-layer `background` drops a later longhand's list** ([task](docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md)) | | | |
| | | | |
