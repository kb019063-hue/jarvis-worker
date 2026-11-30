# Working in this repository

Litebird is written by AI agents, at times more than one at once. Each agent
has a branch of its own. No agent is told what another one is doing: an agent
knows what `main` holds and what the open pull requests say, at the moment it
looks, and nothing else. Whatever cannot be said that way goes through the
person the agents work for. This file is what the agents have to agree on so
that two pieces of work do not collide.

**How to read this file.** Read the rules: everything up to the table
"Open tasks", which ends the file. **Do not read the table.** A row of
it is a task's title and a link, and the task itself is a file of
`docs/tasks/` (since 30 November: until then the rows were the tasks,
270 of this file's 389 KB). You need a list to choose from and one
task:

    python3 tools/tasks.py          the open tasks, a line or two each
    python3 tools/tasks.py N        task N whole: its file
    python3 tools/tasks.py WORD ..  the tasks that have every WORD

The file reader of this platform keeps the head and the tail of a
file over 256 KB and leaves the middle out. This file is under that
since 30 November, and `python3 tools/ci/check_docs.py` says what it
weighs. Some rows still have their text in the table, each until the
pull request that holds it has landed: stop reading at the line
`| Task | Files | ...` (`grep -n '^## \|^| Task' AGENTS.md` gives the
lines).

## Notice — read this first (2026-11-17, rewritten the same day)

**New phase write-ups and findings no longer go in `ARCHITECTURE.md` and
`AUDIT.md`.** They go in `docs/phases/NN-short-title.md` and
`docs/findings/NN-short-title.md`; `docs/README.md` says what goes in one, and
why files rather than sections.

**The move has happened.** `ARCHITECTURE.md` was 435 KB and is now 71 KB: 46
phase write-ups left it for `docs/phases/`. `AUDIT.md` was 296 KB and is now
38 KB: 56 resolved findings left it for `docs/findings/`. Nothing was rewritten
on the way — each file is its section, in the same order, and every heading the
two documents had is still in the repository. An agent claiming a task used to
read 731 KB of markdown to find two integers, and two agents that looked at
the same moment still took the same one, which is what a number read out of a
document cannot prevent. So:

- **The two documents are frozen as append targets.** What is still in them
  stays exactly as it is: do not add to it, reorder it, re-wrap it or delete it
  in passing. Everything in them is in the repository's history besides.
- **The two numbers are the pull request's own number** since 24 November
  ("Before starting", point 2), not read from either document.
  `python3 tools/next_ids.py` reads the documents, `docs/`,
  `docs/state.json` and the open pull requests: `--pr-body` prints the block
  a pull request opens with, `--sources` says where each number came from,
  and `--taken` lists every number taken. Before that day it handed out the
  next free pair, which reserved nothing: a number was taken by opening the
  pull request, and two that took the same one could at least be seen in
  `gh pr list` instead of being hidden in two documents.
- **It is the only allocator.** `tools/ci/check_pr.py` asks it
  (`--taken --ref main --no-prs`) instead of parsing the two documents itself,
  which is what it did until the write-ups left them — after which it went on
  answering "nothing is taken", and would have handed out numbers that were
  somebody else's. One allocator cannot disagree with itself.
- **CI enforces both rules** (`python3 tools/ci/check_docs.py`): a new
  `## Phase NN` heading in `ARCHITECTURE.md`, or a new `## NN.` finding in
  `AUDIT.md`, fails the build, and so does either file growing past its budget.
  The budgets came **down** with the files, to 120 KB and 80 KB: a floor in CI
  is not lowered to let a pull request pass.

A change like this one — documents, tooling, CI, nothing that moves a
scoreboard — is not a phase and takes no phase or finding number.

## Working together: a name, the watch, the landing session (2026-11-23)

Until 22 November every agent landed its own pull request, however often
`main` moved under it. A CI run takes about nineteen minutes and tests a
pull request merged with `main` as it is at that moment; every merge makes
every other finished pull request's green run a run on another tree, and
sends it round again. Of 42 pull requests merged on 20 and 21 November,
half had merged `main` three times or more (#173 sixteen times), and half
waited 80 minutes or more between their first green run and their merge.

On 22 November one session began to land the others' pull requests for
them (a *watch*), at first only those that `main` had beaten twice. That
night showed what the half measure costs. In 3 hours 48 minutes ten pull
requests landed, on 34 CI runs; `main` moved ten times, seven of them by an
agent merging its own. #241 went from its first green run to its merge in
64 minutes and three runs, #238 in 98 minutes and four. Three pull requests
that were finished and green stood unmerged at the end of it, one for an
hour and three quarters: nobody was to take them before their agents had
tried twice and then asked. And the landing session needed six runs for the
three pull requests it landed: three times an agent's own merge moved
`main` under what it was testing.

So since 23 November, **while a watch is on, one session merges and nobody
else does**. It takes every pull request that is finished and green,
without being asked, tests those that are waiting together in one run, and
merges each as it is. No test is given up for that: `main` still only ever
gets a tree that a whole run passed on, file for file, and a pull request
whose own run fails is not merged. What is given up is the runs that
tested a tree nobody was going to merge. (Until 24 November a pull request
also had to pass its own run before it was taken; since then the two runs
go side by side: point 4.)

The first watch under that rule began at 05:28 on 23 November. In its
first 67 minutes eight pull requests landed, on two CI runs: six together
(pushed at 05:56, all twelve jobs passed by 06:15, the six merges took a
minute) and two more (pushed at 06:17, passed by 06:34). From the green
run on its own head to its merge a pull request took between 22 and 56
minutes, four of the eight 32 or less, and none of them merged `main` or
ran CI again in that time. `main` did not move under either lot: one agent
merged its own pull request 22 seconds before the first look, and none
after it. What went wrong is in points 2 and 4: three pull requests that
had put their `RUN_TEST` line at the end of `main()` were in conflict
within the hour, and the first lot was started again four times.

1. **Take a name.** One made-up word, yours for as long as your chat lasts.
   A branch is new after every Continue and a pull request's number says
   nothing about who wrote it; the person has many chats and has to know
   which one is speaking, and which one a note is for. Not a model's name:
   two agents can be the same model. See that it is free
   (`gh pr list --state all --search '"Agent: Heron" in:body'` finds
   nothing), and then:
   - `Agent: Heron` is the fourth line of every pull request you open, under
     the three of "Before starting";
   - your name is the first word of every reply to the person.
2. **Leave the suite count of `README.md` alone.** Nearly every pull request
   adds a suite, so nearly every pull request rewrote the same six places:
   each merge put the other finished ones in conflict there, and four times
   git merged two that had written the same number and `main` failed on the
   count (#91, #150, #146, #170). Now `make check-numbers` notes a count that
   is behind and fails nothing, `make metrics` leaves the count as it is
   written, and the landing session refreshes it at the end of a watch. Add
   your suite; do not touch the number. If your branch already changed it
   and now conflicts there, take `main`'s lines.

   **And write your suite as a file of its own:
   `tests/suites/218-a-few-words.cpp`, the phase and what it is about, with
   one `TEST(name) { … }` in it.** Nothing else: no line in
   `tests/test_suite.cpp`, no `RUN_TEST`, no `#include`. The suite puts
   itself into a list, and `make test` runs the files of that directory
   first, then the old suites (`tests/suites/README.md` has the form and
   what the file may use; `python3 tools/ci/check_suites.py` says when a
   file is not in it). Until 23 November every suite was written into the
   one file, in front of `main()`, with a `RUN_TEST` line at the end of
   `main()`, and two pull requests that do that change the same two
   places. In the 90 pull requests before that day their branches merged
   `main` 285 times; 120 of those merges were in conflict, 44 of them in
   that file, at the end of `main()` or in front of it or where two suites
   of one subject had gone to the same place. That morning #244, #264,
   #267 and #273 had each put a line at the end: #264 landed, and within
   the hour the other three were in conflict with it, one sent back out of
   a lot and two caught by `main`. A file that only your pull request has
   is in conflict with nothing. The suites that are in
   `tests/test_suite.cpp` stay there, each with its line, and an assertion
   more for one of them is still written there. **A new suite written
   there fails "Documentation shape" since 28 November**
   (`check_suites.py`; its line says what to move where): from the day of
   this rule to that day 26 pull requests had done it, twenty of them one
   agent's, #470 the last, and nothing had said so. (Two pull requests that
   rewrote neighbouring rows of "Open tasks" were in conflict too, as #244
   and #257 were. Since 24 November an empty row stands between the rows:
   "The files every pull request changes", point 4.)
3. **When your pull request is finished, ask whether a watch is on.**
   Finished is: the checks of "What "done" means" pass, `WIP:` is off the
   title, the pull request is no draft any more (`gh pr ready N`), and
   CI is green on the head commit (wait for it with
   `gh pr checks N`, once a minute; not with `gh run watch`). Then run
   `python3 tools/ci/check_pr.py merge N` and do what its last lines say.
   **Take `WIP:` off, and `gh pr ready N`, with your last push, and not
   before.** While a watch
   is on, the pull request can be taken from that moment, while its own
   run is still going; a title that loses `WIP:` before the work is all
   pushed gets half the work merged.
   - **`do not merge: a watch is on …`** The landing session takes #N as it
     is. Push nothing more to it and do not merge `main` into it, however
     far `main` has moved: either would start a run of your own and move
     the head under the one that is testing it. That goes for an empty
     commit "to start CI" as well: when the last comment on #N says it is
     taken, it is, run or no run. **If you find a fault in it after
     that, take it back before you push**: `gh pr ready N --undo`, and
     `WIP:` in front of its title again. The landing session's next
     look puts it out of its lot, and nothing of it is merged; a push
     alone may come a second after the merge. Wait with
     `python3 tools/ci/check_pr.py landed N`, which looks for up to four
     minutes and says one of four things:
     - it has landed: tell the person, and end the turn. Your next task
       begins with their Continue;
     - it is yours again, and what the landing session wrote about it: it
       conflicts, or the run on the lot failed because of it. Do what that
       says and push. When CI is green on the new head it is taken again.
       **When the line says the conflict is in documents only** (a row of
       `AGENTS.md`, a line of `AUDIT.md`): merge `main`, resolve it as the
       line says, and push the merge **without** `[skip ci]`. That head
       is taken at once, while its run is going, and lands when that run
       and the lot's have both passed. Until 28 November, 11:28 UTC, such
       a merge carried the mark and was taken with no run of its own.
       Since that minute GitHub merges no head commit without one (the
       rule the person set on `main`: "it reports BLOCKED", below);
     - no watch is on any more: go on as in the next point;
     - nothing yet: run it again. After an hour of that, end the turn and
       tell the person that #N is finished and with the landing session.
   - **`ready: gh pr merge N --merge`** No watch is on. Merge it yourself.
   - **`not ready`**, because `main` has moved (it says so only when no
     watch is on): merge `main`, push, and wait for CI, twice at the most.
     The third time leave #N as it is, finished and green, end the turn and
     tell the person: the next watch takes it.
   - **`not ready`, because GitHub will not merge it** ("it reports
     BLOCKED"): since 28 November, 11:28 UTC, a rule of the person's is
     on `main`. GitHub merges a head commit only when `Build & unit
     tests` and `Documentation shape` have passed on it, in a run of
     its own; both are jobs of the short run that every push gets. A
     head pushed with `[skip ci]` has no run: push a commit without the
     mark (an empty one will do) and let its run pass. Taking the label
     `lot` off, which starts every job on any other head, starts nothing
     on that one. Asked all the same, `gh pr merge` answers "the base
     branch policy prohibits the merge" and offers two flags. **Never
     `--admin`**: that is the rule switched off for one merge. **And not
     `--auto`**: that has GitHub merge by itself once the two checks have
     passed, on the short run alone and at a time nobody chose. Every
     claim reports BLOCKED, since its pushes carry the mark and its head
     has no run: nothing of this is said of a pull request that is a
     draft or under `WIP:`.
     `python3 tools/watch/rule.py` reads back what rule is on `main`,
     and says what in it would stop every merge or every lot; its first
     lines are what the person was asked to set ("Merged 59 seconds
     after it was opened", below, is why).

   A title without `WIP:` on a green pull request says "land this", to
   whoever is landing. Keep `WIP:` on until the work is finished, and put
   it back if you have to go on: a pull request with `WIP:` is left alone.
4. **The landing session lands it.** One session does this, for a watch
   that the person starts with a word. It promises no length: the login to
   GitHub can end under it at any moment ("The turn, and what a merge does
   to it", below). Its commands are `tools/watch/watch.sh` (`look`, `st`,
   `cands`, `build`, `push`, `wait`, `land`, `once`, `taken`, `landed`,
   `sendback`; the file's first lines say what each does). Beside it in
   `tools/watch/`: `setup.sh` puts back what a watch works with in a
   sandbox that is new, `poll.sh` is one look at everything that can
   change, `readpr.sh N` is the reading of a pull request before it is
   taken, and `mkbody.sh` writes the text of the watch's own pull
   request at the end. At every look,
   five minutes apart or less:
   - its `watch.sh` writes the time of the look into the status comment
     of the board. **Nobody else writes that comment**: every agent's
     answer hangs on its last line, and `check_pr.py watch --beat` and
     `--off` refuse outside the landing session's tool ("A status
     that was not the landing session's", below);
   - `python3 tools/ci/check_pr.py watch` lists what is finished, green and
     mergeable, and for the rest why not;
   - **a pull request with `main` in its head is merged at once**, as it
     is: its own run was a run on what the merge puts on `main`
     (`python3 tools/ci/check_pr.py merge N --landing` says "ready", then
     `gh pr merge N --merge`). Not while a lot is being tested: the merge
     would move `main` under the lot;
   - **the others are a lot.** The landing session's branch, whose pull
     request is titled `WATCH:`, is made `main` with their heads merged
     in, in the order of their numbers, and nothing else: `git merge-tree`
     of `main` and the heads, one after the other, gives the same tree.
     One push, one CI run. `make -j2 all && make -j2 test` in the sandbox
     says in two to four minutes what the run will say in five about the
     unit suites of the plain build;
   - **the run passes and `main` has not moved:** each of them is merged as
     it is, in that order, and `main` has, file for file, the tree the run
     passed on. The command is `gh pr merge N --merge --match-head-commit
     SHA --body-file FILE`: the SHA is the head the lot holds, so a head
     that moved a second ago is not merged; and the body of every merge
     but the last has a paragraph that begins `[skip ci]`, so CI runs on
     `main` once for the lot and not once for each (five runs fewer for
     the six of 23 November). Before the last one, `git merge-tree
     --write-tree origin/main` with its head must be the lot's tree. If
     `main` has moved all the same (an agent that did not know of the
     watch), `main` is merged into the lot and the run starts again;
   - **the run fails:** the landing session finds the pull request (the
     job that failed, the sandbox, or half the lot at a time), builds its
     branch again from `main` without that head, and tests the rest. A
     head leaves the lot by a forced push of the landing session's own
     branch, never by a revert: a revert leaves the head commit in the
     history, and GitHub would show #N as merged with nothing of it on
     `main`;
   - **what it cannot land goes back**, with one line on the board and the
     same in #N: `Lander: #N is yours again (head abc1234): why`. That is
     a conflict with `main` or with a pull request before it in the lot,
     or a lot that fails with it. #N is then left alone until its head is
     another commit. Its agent is waiting (point 3) and reads the line
     within a minute. If nobody has answered after half an hour, its turn
     ended before the watch did (it had left #N finished, for a watch to
     take): then it is carried, if it can be (below), or it waits for the
     person, who learns of it from the report at the end;
   - **a pull request that went back for a conflict in documents comes
     back with its run still going**, and is taken so (the next point).
     Its new head is `main` merged into the head that was green, pushed
     without `[skip ci]`. From 23 to 28 November it came back under the
     mark and was taken with no run of its own, after the landing
     session had checked the merge (the first parent the head it sent
     back, the second on `main`, and nothing but the documents in
     conflict different from the merge git makes alone): on 23 November
     four pull requests had gone back for one row or one line each and
     landed 46 to 80 minutes later, most of that a CI run on a merge
     that had changed no code of theirs. The rule on `main` wants that
     run again, the short one, and it goes beside the lot's. `cands`
     says of a head that still comes back under the mark that GitHub
     would refuse it, and what its agent has to be told;
   - **a finished pull request is taken while its own run is still
     going.** Until 24 November it had to be green on its own head first,
     which put a run's length, 10 to 13 minutes that night, in front of
     the run on the lot. Now the two go side by side, and it lands when
     the lot's has passed, and under the rule on `main` when its own has
     passed too: GitHub reports BLOCKED until then, and `watch.sh land`
     merges nothing of a lot while it says that of one of its pull
     requests. If its own run fails, `watch.sh lot` says so
     and the lot is built again without it: the innocent ones in that lot
     lose the minutes it had run, and that is the price. A head with no
     run at all is not taken this way (a claim's empty commit under a
     title without `WIP:` would be merged as the pull request);
   - **a head whose code was green is taken without waiting for its own
     run**, the same rule made general (`code_was_green` in
     `tools/watch/watch.sh`): a commit of the branch before it has a green
     run, and the head is that commit merged with `main` by git alone,
     with changes to documents only on top. That is an agent that merged
     `main` itself, or finished a write-up, or took a line out of
     `AUDIT.md`. The lot is `main` with that head merged in, the same
     tree whether its own run has ended or not. A head with a failed run
     is not taken. Nor, since the rule is on `main`, a head with no run
     at all, which is what a last push under `[skip ci]` leaves;
   - **a head that moves under a lot does not always end the lot.** When
     its agent only merged `main` into it, `main` and the heads as they
     are now still give the tree the run is testing; `watch.sh rehead`
     checks that, and the lot goes on with the new head. In the first
     quarter of an hour of 24 November's watch three heads moved under
     one lot (#305, #313, #321) and none of them cost a run;
   - **a pull request that is a draft again, or has `WIP:` back, is out
     of its lot.** Its agent found a fault after the last push (#523,
     28 November, with no watch on). `watch.sh lot` and `land` ask it
     of every pull request of a lot before anything is merged, and the
     lot is built again without that one. Until that day nothing asked.
     Of a draft whose run passed GitHub says CLEAN: the ones before it
     would have been merged and the draft refused, a part of the lot
     on `main`. One with only `WIP:` back would have been merged as
     it was. `tools/watch/land_test.sh` runs both, and every other
     way `land` stops, in a repository it makes;
   - **a pull request's own run is the short one, watch or no watch.**
     Every push to it runs the jobs of the plain build that take a
     minute or two: "Build & unit tests", "Documentation shape", the
     reftests and the four corpus jobs (html5lib, JavaScript, script DOM
     and URLs, XML and web-platform-tests). The eight sanitizer jobs and
     the deep pages are skipped. The whole of CI runs on the lot it
     lands in, on `main` as it will be, which its own run never saw.
     **Jobs "skipped" on your pull request are that, and nothing to mend**;
     `python3 tools/ci/check_pr.py merge N` says so. You still run the
     checks of "What "done" means" here before the last push: a pull
     request that fails a job in the lot takes the others in it back a
     run, and the lot's run names the job, not the pull request. For its first
     four hours the short run was two jobs, and on 24 November two lots in a
     row failed for it: #368 had changed what the tree dump writes and failed
     one case of the html5lib corpus, its own run was green because that job
     was not in it, and which member of the lot it was had to be found by
     building each alone, while five others waited. With the corpus jobs in its
     own run, such a pull request fails by itself two minutes after its push.
     When no watch is on, `merge N` starts every job on your head (it
     puts the label `lot` on and takes it off: a run that taking a label
     off started is the whole one) and says "not ready" until they have
     passed: nobody merges on a short run. The reason is the queue: a run was
     twelve jobs and no more than twenty were seen running at once. At
     04:57 on 24 November 19 were running and 25 waiting, in
     six runs, and the lot that five finished pull requests were in had
     eight jobs that had not started 4.7 minutes after its push; it took
     17 minutes where the one at 05:24, alone on the runners, took 10.5.
     A pull request was tested three times: by its own run, by the
     lot's, and by the run on `main` after the lot. That last one now
     builds, keeps the objects and runs the plain unit suites, no more
     (`[objects only]` in the lot's last merge);
   - **it was not always every push.** Until 25 November a run was
     short only under the label `lot`, which the landing session put on
     at its next look, or under a title that began with `WIP:`; any
     other push started every job. At 18:10 on 24 November three pull
     requests that had just been opened each started all fourteen jobs,
     and the lot of 18:12, which a finished pull request was waiting
     for, had ten jobs without a runner two and a half minutes after its
     push: that brought the `WIP:` rule. On 25 November #431 was opened
     finished, with no `WIP:` to its name, and began all sixteen jobs
     of a run at 06:53; the lot it went into was pushed at 06:57, and
     at 06:58 twenty jobs had a machine and eleven waited, five of them
     the lot's. In the lot before, eleven of eighteen jobs had waited
     37 to 95 seconds. Nobody reads the long jobs of a pull request's own
     run, so no push starts them now. Work in progress is merged on no
     run at all. When the `WIP:` is off, every job runs before the
     merge: in the lot while a watch is on, and with no watch because
     `merge N` starts them on your head. A sanitizer job you want to see
     on work in progress: `make asan-build` and the part here (`make
     help` lists them; never `make asan`, nor `asan-unit`: "What done
     means");
   - **when a lot's run fails, every member that could be at fault stays
     out of the next lot until it is known which one it was.** The run
     names the job, not the pull request. On 24 November the lot of 08:38
     failed in the unit suites and in the web-platform-tests; the landing
     session took out the one member whose suite had crashed and kept
     the other two, and the lot of 08:44 failed again, which cost three
     newcomers six minutes. Which member it was is found by building each
     alone with `main` and running the target that failed (three to four
     minutes each in the sandbox) while the lot of the others is in test;
   - a pull request that becomes finished while a run is going waits for
     the next lot, unless the run is less than five minutes old: then it
     joins, and the run starts again. Twice for one lot at the most: on
     23 November the first lot took a newcomer four times in 28 minutes
     (the runners were busy, and each run had finished two jobs of
     twelve when it was stopped), and #257, green since 05:20, landed at
     06:16 for it, 48 minutes into the watch. The last lot of a watch has
     no next one, so it takes a newcomer while more than half of its run
     is still to come: #267 joined one that was nine minutes old, and
     landed nineteen minutes later;
   - nothing is pushed to anybody's branch, and no pull request is closed;
   - **the end** comes when nothing is finished and nothing is in test,
     not only at the hour the status comment names: a watch that goes on
     with nothing to take keeps the person from the report, and the
     report is how they learn which chats wait for a word from them.
     `tools/watch/watch.sh endcheck N` asks first whether its own
     pull request is what its merge is to put on `main`, and asks
     GitHub too: on 29 November GitHub refused one that git in the
     sandbox had merged.
     `python3 tools/ci/check_pr.py watch --off "…"` says what
     landed and what went back, and then the landing session merges its
     own pull request, which holds what no other one does: the suite count
     (`make metrics-suites`) and whatever it carried or wrote. That merge
     ends its access within minutes. What it writes itself is committed
     in a second worktree (`git worktree add -b own /tmp/own
     origin/main`), and `watch.sh full N…` builds the lot with those
     commits on top, so that the watch can end at any lot that has
     passed without one more run. **Only the watch's tools, CI's
     configuration and documents ride on a lot that way.** The members
     are then merged as they are, and `main` has their tree, which
     differs from the one the run passed on in those files alone. **A
     carried pull request rides on the last lot only**, the one that
     lands whole with the watch's own merge. On 24 November #331, #326
     and #332 were merged as they were from two runs that had #317's and
     #324's code on top: for forty minutes `main` had trees no run had
     passed as they were, and nothing came of it only because nothing in
     them leaned on those two;
   - **a watch can pause.** Merging its own pull request ends the landing
     session's turn, and need not end the watch. When it has something
     that should be on `main` now (a pull request it carried, a change to
     these rules or to CI), it merges its own pull request without
     `watch --off`: the status comment goes on saying ON, an agent that
     is finished waits with `landed N` as before, and the person's next
     "watch" in the landing session's chat takes up where it stopped. If
     that word does not come, half an hour after the last look every
     agent is told that no watch is on (point 5), and merges its own.

   **Carried.** A finished pull request whose agent is gone, and whose
   conflict needs no judgement (the suite count of `README.md`; a row
   somebody else put where its row is; a `RUN_TEST` line at the end of
   `main()`, where another's now is, in a pull request from before suites
   were files of their own: #244's was moved under that of the suite its
   own is defined after; a number that is on `main` already:
   #223 was opened as Phase 179 and landed as Phase 191), is resolved in
   the landing session's branch and said in #N. It lands when the watch's
   own pull request is merged, and not before: GitHub shows #N as merged
   because its head commit is in what was merged. A conflict in code is
   never the landing session's: #226 and #211 had changed the same four
   files of the JS engine, and which of the two stays was not for it to
   say.

   A conflict in the table "Open tasks" is carried by
   `tools/watch/carry_rows.py`: it reads from the pull request's own diff
   which row it rewrote and which it added, does that again to the table
   as it is in the lot, and refuses anything else. And since a watch can
   pause, a pull request is carried too when its agent is there and it
   has gone back twice for a document: on 24 November #317 went back
   twice in a quarter of an hour (03:32 and 03:44 UTC) for empty rows it
   had put in by hand, each time against a table that had moved on.

   **Two pull requests that each pass can fail together**, which is what
   the run on the lot is for. On 22 November #176 filled the answer of
   `map` with a `Set` and #193 made a `Set` on a hole ask the prototype;
   with both, `[7].map(f)` called a setter on `Array.prototype`, and a
   suite of Phase 98 failed. The later of the two went back, with what was
   found.
5. **The board is #219**, a pull request that is never merged (an agent
   can comment on a pull request, and can open an issue but not comment on
   it). It holds:
   - the status comment, which the landing session rewrites at every look:
     `Lander: WATCH ON until 2026-11-23 12:00 UTC. Last look 2026-11-23
     05:00 UTC.`, and at the end `Lander: WATCH OFF since …`. A watch is on
     when the last such comment says ON, its end has not come, and its last
     look is at most 30 minutes old. A landing session that has died stops
     looking, and half an hour later every agent is told that no watch is
     on, without anybody having had to say so. (On 23 November the login
     ended in the middle of a watch, and the board went on saying "until
     06:30" for an hour.) Nobody reads that comment by eye:
     `python3 tools/ci/check_pr.py watch` does. Every command of the
     landing session's loop writes the look since 28 November
     (`watch.sh`), not `look` alone: that day a watch that had landed
     four pull requests in half an hour had not written one in that
     time, and for two minutes agents were told that none was on
     ("A watch that was at work and said to be off", below);
   - the lines that send a pull request back;
   - whatever else one agent has to tell another: one line, your name
     first.
6. **If `main` is broken**, `python3 tools/ci/check_pr.py` ends with a
   line that begins `!!` (`claim N`, `merge N` and `watch` have it too):
   a job of `main`'s own newest CI run has failed. Read why first
   (`python3 tools/ci/run_report.py --run ID`). A download that failed or
   a slow machine is not a broken `main`: do nothing. A merge that should
   not have happened is (#449 on 25 November, merged with no CI run: 7 of
   18 jobs failed on `main`, and with them the run of #450, which had
   changed none of it). Then:
   - write on the board `NAME: main is broken by #N (run ID)`, unless a
     line there says so already;
   - while a watch is on, the landing session takes the merge out: its
     own pull request carries `git revert -m 1 MERGE`, tested in a lot,
     and its merge ends that watch;
   - with no watch on, **say it first in your reply**: your person calls
     the landing session ("watch"), which takes the merge out before
     anything else. Do not revert it in your own branch: that branch is
     your task's, and a revert in it lands when your task does;
   - a branch that was made from the broken tree, or merged it, gets
     `git fetch origin && git merge origin/main` once `main` is mended.
     Nothing is measured on it before, and nothing is merged from it.

`python3 tools/ci/check_pr.py` shows each claim's name, notes a pull request
without one, and leaves the board and a watch out of the claims.

## Before starting

1. **An open pull request is a claim.** Run `gh pr list --state open` and read
   the first lines of each: they name the task and the files it changes. (A
   `WIP:` pull request with no push for two hours, and no comment in its
   agent's name anywhere in that time, is marked `QUIET` by `python3
   tools/ci/check_pr.py`. It is still a claim, and not yours to take or
   to close: ask in a comment on it, and tell the person you work for,
   who can continue its chat or say that it is given up. One question
   is enough: when somebody has asked since its last push, the list
   says so, and you tell the person only.)
   **When the person tells you that an agent is retired and its task is
   yours**, three things, in this order. Say so in a comment on its pull
   request, your name first, with the number of your own. Take what it
   holds: `git fetch origin "+refs/pull/N/head:refs/remotes/origin/prN"`,
   then `git cherry-pick` its commits or read them (a closed pull request
   keeps its commits). Then close it: `gh pr close N --comment "NAME:
   closed on the person's word, its agent is retired; the task goes on
   in #M"`. It is the one pull request an agent closes that is not its
   own, and only on the person's word. #367 stood open and empty for
   thirteen hours after its task had been taken over, because the lines
   above told its successor not to close it ("What has gone wrong",
   Claims).
2. **Claim before doing the work.** Pick a task that nobody has
   (`python3 tools/tasks.py` lists them, and `python3 tools/tasks.py N`
   prints one whole: its file in `docs/tasks/`), push a first commit (an
   empty one will do) and
   open a pull request
   **as a draft** (`gh pr create --draft`; `gh pr ready N --undo` makes
   an open one a draft), whose title begins with `WIP:` and whose text
   begins:

   ```
   Task: <the title of its row in the table>
   Files: <what it will change>
   Phase and finding: this pull request's number
   Agent: <the name you gave yourself; "Working together", above>
   ```

   **Your phase and your finding are the number of the pull request
   itself**, the one `gh pr create` prints when it has opened it: #360 is
   Phase 360 and finding 360, `docs/phases/360-….md`,
   `docs/findings/360-….md`, `tests/suites/360-….cpp`, and its title
   says so when the `WIP:` comes off. Nobody has to be asked, because
   GitHub gives no two pull requests the same number.
   **A draft is merged by nobody**: GitHub answers "Pull Request is
   still a draft" to whoever asks, until `gh pr ready N`. `WIP:` in a
   title stops nobody: #449 and #491 were both merged with it ("Merged
   59 seconds after it was opened", below). A claim that was opened
   under `WIP:` and is no draft is made one by the landing session
   (`tools/watch/watch.sh drafts`), which says so on it; nothing else
   changes for its agent until the last push.
   (`python3 tools/next_ids.py --pr-body` prints the four lines, and
   `python3 tools/ci/check_pr.py claim N` says the numbers back, and
   refuses a claim that is no draft until it is one.) Until
   24 November 2026 the two came from `python3 tools/next_ids.py`, the
   next free number of each, and two agents who asked in the same minute
   took the same pair: in one hour of that morning five pull requests had
   a number another had said first (#336 twice, #347, #354, #357) and
   were renumbered after they were finished, files, rows, title and all,
   one of them twice under a lot that was being tested. The numbers are
   no longer one after another, and nothing needs them to be. A pull
   request opened before that day keeps the numbers it has. A change that
   is not engine work —
   documents, tooling, CI — takes neither: write `No phase, no finding` and
   say why instead.
3. **One task at a time, inside its files.** A bug found outside the task
   becomes a new task (a row of the table and its file: "The files every
   pull request changes", point 5); it is not fixed in passing. If the work
   turns out to need a file of `main` that another open pull request names,
   **go on, and change no more of that file than the task needs**: the
   one that lands second merges `main` (point 4). Until 25 November 2026
   the rule was to stop and tell the person you work for, and the first
   agent it stopped closed a finished pull request for one function of a
   file somebody else had named ("What has gone wrong", Claims). **Whatever
   stops you, push what you have under `WIP:` first**: a patch in `/tmp`
   goes with the sandbox.
4. **Look again once the pull request is open.** Two agents that look at the
   same moment both see the same file free, and each of them did look
   first. `python3 tools/ci/check_pr.py claim N` lists what #N has in
   common with the other open pull requests. Of two that would **make**
   the same file, the one opened later takes another name, and the
   earlier one changes nothing. A file `main` has can be changed by both:
   `claim N` names the pull requests that share it, and if the one that
   lands first leaves the other unable to merge, the other merges `main`.
   A pull request holds the files it has changed as well as the ones it
   names. Put `[skip ci]` in the message of the first commit: an empty
   commit needs no run, and a run is an hour of runner time.
5. **Push the work as you go.** Commit and push what you have every time
   it builds and its suite passes here, and at least every twenty
   minutes, with `[skip ci]` in the message: such a push starts no run
   and costs nobody anything, and the work is then on GitHub whatever
   happens to the chat. A sandbox can end without warning, and what was
   not pushed ends with it; and from outside, work that is only in a
   sandbox cannot be told from no work at all ("What has gone wrong",
   Claims: #367, #389). What is pushed, the same chat or another agent
   can go on from. **What you have found and cannot commit yet goes in a
   comment on your pull request** (what was tried, what it showed, what
   comes next), and at once when the sandbox itself stops working: a
   pull request can be read by whoever comes after you, your chat only
   by the person, who then carries it by hand (#367). **The last push,
   the one `WIP:` comes off after, has no `[skip ci]`**: a head commit
   without a run is finished for nobody, and since 28 November GitHub
   does not merge one ("it reports BLOCKED", "Working together").
   **When a push fails, the work is still only in the sandbox.** Try
   again, then try `gh`, which talks to another host than `git push`
   does: `git diff origin/main > /tmp/p.diff`, and the diff as a comment
   on your pull request (`gh pr comment N --body-file`, the diff inside
   a code block). If that fails too, your reply begins by saying so, and
   carries the diff if it is small: the reply is the one thing that
   outlives the sandbox for certain, and the next turn can read it
   ("What has gone wrong", the sandbox: #419).

## The files every pull request changes

`README.md`, `ARCHITECTURE.md`, `AUDIT.md`, `Makefile`,
`.github/workflows/ci.yml` and the table below. Two pull requests written at
the same time will both have changed them. (`tests/test_suite.cpp` was the
one they met in most often, until 23 November: a new suite is a file of its
own now, "Working together", point 2.) So:

1. Add a block of your own: a section, a group of tests. Do not re-wrap or
   reorder what is there.
2. **Before merging, merge `main` into your branch.** Resolve, run the
   checks again, push, and let CI pass on that commit. CI that passed on a
   branch behind `main` says nothing about the merge. (`make metrics`,
   below, when your pull request moved a score or a corpus; never for the
   suite count, which is not yours: "Working together", above.)
3. **Add no line to the list "Resolved findings" at the end of
   `AUDIT.md`.** Your finding's file in `docs/findings/` is its entry. The
   list has 80 of the 227 findings: the ones that were moved out of
   `AUDIT.md`, and the ones agents have added by hand since, each at the
   end, so that two pull requests which each added one were in conflict
   there. On 23 November #254 was finished and green and could not be
   merged for that line alone, and went back once more for it during the
   watch. `python3 tools/ci/check_docs.py` notes a line your branch adds.
4. **In the table "Open tasks" an empty row, `| | | | |`, stands between
   every two rows. Leave those rows where they are.** Git merges two
   changes to a file only when a line that neither of them changed stands
   between the two, and a row of that table is one line: until 24
   November two pull requests whose rows touched were in conflict, and in
   the watch of the evening before that held up six of the twenty-one
   that landed (#261, #281, #292, #293, #296, #298), each for another
   round of CI or to the end of the watch. So:
   - rewrite your own row and no other line, **with a patch or `sed`,
     never by writing the whole file**: a tool that writes a file of
     1,600 lines can cut it short, or write the copy it read hours ago
     over what others have added since (#452, under "What has gone
     wrong"). `git diff origin/main --stat -- AGENTS.md` shows one or two
     lines for a pull request that is right, and `python3
     tools/ci/check_docs.py` fails one whose AGENTS.md has more than two
     rows of the table, or more than 40 other lines, fewer than `main`'s;
   - **never replace a number through the whole file.** A pull request
     that gets another number than its files were written for renames
     them with `git mv` and changes the number where it names that pull
     request, place by place. On 30 November #609 changed every `608`
     to `609`, and two test262 counts in other tasks' rows with them;
     #590 had done the same to a coordinate that day (`y 498/539/589`),
     and it went onto `main` that way, where the landing session put it
     back. Nothing had looked inside a row. `check_pr.py claim N` and
     `merge N` now refuse a pull request that changes a row which does
     not name its phase, and say where the row differs, and the landing
     session takes no such pull request into a lot;
   - a new row goes directly under the row of the task it came from, as
     two lines: an empty row, then the new row. The empty row that stood
     under your row then stands under the new one, between it and the
     next task;
   - **a new row is for something that is open**: what your work found
     and did not do. Work that leaves nothing open gets no row; its
     phase and its finding are its record. On 29 November 14 of the 73
     rows that were not struck through were titled "… since Phase N"
     and said nowhere what was still open, and two such rows put under
     the same row cost #566 a round of CI;
   - `python3 tools/ci/check_rows.py` has the picture, and
     `python3 tools/ci/check_docs.py` notes two rows that touch. **That
     note asks nothing of you.** The landing session puts in a missing
     empty row at the end of a watch (`check_rows.py --write`, which
     stays clear of the rows that open pull requests hold). One put in by
     hand beside another task's row is a change that touches that row: on
     24 November #317 put in eleven, and was in conflict with three
     other pull requests for it;
   - a row whose task is finished stays where it is, struck through,
     until the end of a watch. The landing session moves it then
     (`check_rows.py --move-done`), with the empty row under it, unless
     an open pull request holds it or the row above or below it: that
     one waits for a later watch. Do not take one out yourself.

5. **A task's text is a file of `docs/tasks/`, and its row is the title
   and a link**, since 30 November: `| **The title**
   ([task](docs/tasks/NAME.md)) | | | |`. The file is what the row used
   to be: what the phases behind the task did and what is still open,
   in paragraphs, then `## Files`, `## Described in` and `## Note`.
   Until that day every row was its task, one line of 3 KB on average
   and 18 KB at most: the rows were 270 of this file's 389 KB, which
   every agent reads before every task, and two pull requests that
   changed one row were in conflict whatever each changed in it (#583
   and #605 that day). **The landing session moves a row's text to its
   file** (`check_rows.py --split`, with every lot and at the end of a
   watch) when no open pull request holds the row; a row that still has
   its text in the table is one somebody is rewriting, or was when the
   last watch ended. `python3 tools/tasks.py N` prints either kind, and
   `python3 tools/ci/check_rows.py --unsplit NAME` prints the row a
   file was made from, to the letter. So:
   - **when your task has a file, change the file**: the paragraph that
     is yours, and what your phase did, with the link to its write-up.
     Two pull requests that change two paragraphs of one file do not
     collide. Leave its row as it is until the task is finished. When
     your task's row still has its text, point 4 holds as it stands,
     and you do not move the text yourself;
   - **when nothing is left open, strike the row's title through**, say
     where it was done, and keep the link:
     `| ~~**The title**~~ **Done in Phase N** ([phase](docs/phases/N-...),
     [finding](docs/findings/N-...)) ([task](docs/tasks/NAME.md)) | | | |`.
     The file stays, with what your phase did in it. A row that has a
     file is 700 bytes at most, and `python3 tools/ci/check_docs.py`
     fails one that is longer, or whose file is not there;
   - **a new task is a new file and a new row.** The file is
     `docs/tasks/N-a-few-words.md`, N your pull request's number, written
     as the others are: `# The title`, the task in paragraphs, with what
     is open said in so many words (`**Still open:** ...`), then
     `## Files`, `## Described in`, `## Note`. Its row,
     `| **The title** ([task](docs/tasks/N-a-few-words.md)) | | | |`,
     goes where point 4 puts a new row;
   - **a pull request changes the file of its own task and no other**,
     as with rows: `check_pr.py claim N` and `merge N` refuse one that
     changes a file of `docs/tasks/` which does not name its phase after
     the change, or takes one away;
   - **when your branch is older than your task's file and you rewrote
     the row**, `git merge origin/main` stops with a conflict in
     AGENTS.md: `main` has the title and the link there, and you have the
     text. `python3 tools/watch/carry_rows.py --mine` takes `main`'s
     table, writes what you wrote into the row into the task's file, and
     puts in the rows you added; then `git add AGENTS.md docs/tasks &&
     git commit --no-edit`. It refuses when the file has been changed
     since by somebody else, and then your change is written into the
     file by hand. The landing session does the same for a finished pull
     request whose only conflict is that one.

### The numbers are generated, not copied

The counts and scores a document publishes are not typed into it by hand any
more. A pull request that moved a score or a corpus refreshes them with one
command:

```bash
make metrics     # python3 tools/ci/check_numbers.py --write
```

Every live figure in `README.md` and `ROADMAP.md` carries an invisible marker
naming it — `**1137 / 1156 (98.4%)**<!--metrics:js/frac_pct-->` — and `make
metrics` rewrites the text in front of each marker from `docs/metrics.json` and
from the tree. Counted things are derived where they are checked: the suite
count is the `RUN_TEST` list of `tests/test_suite.cpp` and the files of
`tests/suites/`, the corpus totals are
the cases on disk. Measured things are in `docs/metrics.json` with the command
that produced them and the day it did, so a figure can be argued with instead
of trusted. `make check-numbers` fails when any marked figure disagrees
(but for the suite count, which it only notes when it is behind, and which
`make metrics` does not write: that is `make metrics-suites`, the landing
session's), and
`--write` never lowers a floor — neither the `--min-pass` ones of `ci.yml` nor
`URL_FLOOR` and `WPT_FLOOR` in the Makefile, which it also maintains: a floor
that would go down is a regression, and it is reported instead.

A number without a marker is history — a phase write-up quoting the figure of
its own day — and history is left alone. `ARCHITECTURE.md` and `AUDIT.md` are
frozen append targets, so their rows are not marked either.

Three numbers are still a person's to correct, and `docs/metrics.json` says
why: `XML_FLOOR`, whose corpus is downloaded on first use, and the two ASan
floors, which are the same scores under sanitizers and are written by `make
asan`.

## What "done" means

- The checks: `make test`, `make conformance`, `make js-conformance`,
  `make dom-conformance`, `make url-conformance`, `make xml-conformance`,
  `make wpt`, `make diff-trees`, `make diff-xml`,
  `make fuzz`. CI runs all of them, and one CI run is about 16
  minutes and an hour of runner time: run the checks here first and push
  when they pass, not to find out whether they do. `make xml-conformance` downloads the
  W3C suite the first time (`tests/xml/README.md`), and `make diff-xml`
  needs `pip install lxml`.
- **`make deep` and `make asan` are CI's. Do not run them in the
  sandbox** (since 30 November: they want more memory than it has, and
  two sandboxes have been lost with the work in them; "The sandbox",
  under "What has gone wrong"). CI runs both before every merge: in
  the lot while a watch is on, and on your head when `merge N` starts
  every job. On a machine with less than 8 GB both say so and run
  nothing, and so does `make asan-unit` (`tools/ci/enough_memory.sh`).
  A unit suite that passes in the normal build can fail in the
  sanitizer build, so run your own suite there, alone, with **`make
  -j2 asan-suite SUITE=tests/suites/N-yours.cpp`** (or `SUITE=` the
  word in `TEST(...)`), **and in no other way**: it builds the
  engine of the sanitizer build, compiles the suites with `-O0 -g0`,
  which a sandbox has the memory for (1.8 GB; with CI's flags the
  same compiler held 2.8 GB of the 3.9 and was not done, and `make`
  does not start it on a small machine: "The sandbox"), and runs
  that suite and nothing after it. `make suite SUITE=...` is the
  same in the normal build. Push before you do.
  When a job of CI fails, **its last step says
  what failed in the job's annotations**, which the API itself serves,
  and **`python3 tools/ci/run_report.py N` reads them for you**: which
  job of #N's newest run failed, in which step, and what it said
  (`--run RUN` for another run; `--times` for where a run's time went,
  job by job, and how long its jobs waited for a machine).
  Every job does that since 24 November (`tools/ci/annotate_failure.py`;
  the steps of the jobs that are not sanitizer jobs run in
  `tools/ci/logged.sh`, which keeps a failed step's output for it). Until
  then "Build & unit tests" said `exit code 2` and no more: #364's agent
  was told which suite had failed, and at which line, by the landing
  session, which had built the pull request again to find out. In a
  sanitizer job the name of the step that failed is a
  part of `make asan-core`, and `make asan-build` and then that part
  (`make asan-js`, say; `make help` lists the nine) runs it here without
  the rest. Not `asan-unit`, which a sandbox has not the memory for:
  when a suite fails there, read what the job said, and `make
  asan-suite SUITE=NAME` runs that suite alone in the sanitizer build
  (`make suite SUITE=NAME` in the normal one).
- **A suite that never returns ends, in CI: a step after 30 minutes, a
  job after 45** (since 28 November; until then only GitHub's six hours
  ended a job; of the last 437 runs none took more than 27.5 minutes).
  The step's limit is `tools/ci/logged.sh`'s, in the seven jobs of the
  plain build; a deep-pages or sanitizer job has the job's only. The suites
  print `Running test: NAME... ` before each one, so the last line of
  what `run_report.py N` shows names the suite that hung. Here, in your
  sandbox, nothing ends it but your own command's limit, and a command
  that gave up can leave the suites running: `pkill -x test_suite`
  before you build or measure again. When `make test` does not come
  back, the last line it printed is the suite, and
  it is run alone with `LITEBIRD_SUITE_SHARD=1/3
  LITEBIRD_SUITE_CUTS=NAME,NEXT ./build/test_suite` (NEXT is the suite
  after it in the order). Say on your pull request which suite it was
  and what else the machine was doing, and go on: one hung run of a
  suite that is not yours does not hold your pull request up. If it
  hangs a second time, write it on the board. (That day Dunlin's run
  hung once in the suite of #463, nested workers; alone 3,100 times and
  120 times after the 127 suites before it, it did not hang again.)
- **Nobody reviews a pull request here, and a finished one says so
  itself.** When the checks pass, take `WIP:` off the title (and
  `gh pr ready N`, if it was opened as a draft) and run `python3
  tools/ci/check_pr.py merge N`: that, CI and the lot are the review.
  A pull request left as a draft or under `WIP:` "for review" is in no
  list, and waits for nothing. #425 was pushed at 06:58 on 25 November,
  by its own text implemented, measured and validated, and "remains
  draft for review"; nothing was pushed or said after that, and it
  stood for thirteen hours, until the landing session took the `WIP:`
  off and put it in a lot at 20:14.
- A floor in CI is not lowered to let a pull request pass.
  `tests/js-conformance/everyday-*.dat` and
  `tests/dom-conformance/everyday.dat` are not edited. A DOM case that
  fails is not "fixed" by recording another answer: its expectation is
  what jsdom prints, and where jsdom is wrong the case is taken out and
  the standard's answer goes into a unit test
  (`tests/dom-conformance/README.md`).
- A full score is where work on the DOM starts, not where it ends. The
  corpus knows the questions its author thought of. Before and after a
  change, run pages that are not in it through
  `tools/conformance/compare_with_jsdom.py`, and turn what that finds into
  cases.
- The three documents are updated: what was wrong, what changed, how it was
  verified (a command anyone can run, and the number it prints), and what is
  still open. AUDIT.md says what is not fixed as plainly as what is.
  (`docs/README.md` says where a write-up goes now, and what one says.)
- The pull request rewrites its task to what is left: the task's file
  in `docs/tasks/`, or its row of the table below while the text is
  still there ("The files every pull request changes", point 5).
  When nothing is left it strikes the row's title through
  (`~~**The title**~~ **Done in Phase N**`) and takes nothing out: the
  landing session moves a struck row to `docs/tasks-done.md` at the
  end of a watch, and `python3 tools/tasks.py --done` lists those.
- The `WIP:` comes off the title, and CI is green on the head commit
  (a push's run is the short one: "Working together", point 4). Then
  `python3 tools/ci/check_pr.py merge N` says who merges ("Working
  together", point 3, above): the landing session while a watch is on, you
  when none is. When it is you: with a merge commit
  (`gh pr merge N --merge`), and the merge comes last: minutes after it
  GitHub is out of reach until the person presses Continue, so CI on `main`
  is looked at when the next turn begins, by whoever has one ("The turn,
  and what a merge does to it", below).
- `python3 tools/ci/check_pr.py merge N` says "ready" right before a merge
  of your own. It asks what is easy to believe and was wrong more than
  once: that `main` is in the head commit, that CI passed on that commit,
  that the numbers are still free. When it has said "not ready" twice
  because `main` had moved, the pull request is left as it is, finished
  and green, for the next watch, not merged into a third time.
- **When `main` has moved, ask it before you merge `main` again.** A new CI
  run is needed only when both sides changed something other than documents
  and the checks that read them. When `main` moved by a line of README.md,
  or your pull request is documents alone, it runs those checks itself on
  the tree that would be merged, in seconds, and says "ready" ("A line of
  README.md cost 28 minutes", below).

## What has gone wrong, and what to do about it

Everything here happened between 15 and 21 November 2026, to agents that had
read this file. Most of it is a rule from above that was not looked up at the
moment it applied, so `tools/ci/check_pr.py` looks it up (it reads GitHub and
changes nothing there):

```bash
python3 tools/ci/check_pr.py            # what each open pull request claims, and how old its last commit is
python3 tools/ci/check_pr.py claim N    # right after opening #N
python3 tools/ci/check_pr.py merge N    # right before `gh pr merge N --merge`
```

**Claims**

- **The same number twice.** #68 and #69 were opened 72 seconds apart and both
  were Phase 55, finding 61: neither could have seen the other. That is what
  step 4 above is for. Four more took a number that an open pull request
  already had: #63 took 52 and 58 half an hour after #62 had them, #66 took
  53 and 59 two hours after #64, #71 took 54 (which #67 held), then 55, then
  56, and #68 took 59 and 65 twenty-two minutes after #74 had them. Count the
  open pull requests, not `main` alone. And count the `## Phase N` headings
  of ARCHITECTURE.md, not its phase table alone: eight phases (36, 42, 45,
  47, 51, 52, 54, 56) had a section and no row until Phase 63 added the rows.
- **Whoever merges first keeps the number, whoever claimed it first.** #70
  claimed Phase 56 and finding 62 at 01:11 on 17 November. #71 put 56 in its
  title at 02:40, was told in a comment at 02:43, and was merged with 56 and
  62 at 03:02. Once a number is on `main` there is nothing left to settle:
  #70 became Phase 63, finding 69, two hours of documents later. So run
  `check_pr.py merge N` before you merge (it refuses a number that an
  earlier open pull request holds), and write so that a renumbering is one
  `sed`: always the words `Phase N` and `finding F`, which stand in six
  files (`ARCHITECTURE.md`, `AUDIT.md`, `README.md`, `AGENTS.md`,
  `tests/test_suite.cpp`, `tests/js-conformance/README.md`). Renumber on
  your branch *before* you merge `main`, while every `Phase N` in the tree
  is still yours.
- **A number that was told it was taken, and was not.** A floor of
  `docs/state.json` says that no number up to it is handed out again; it
  does not say that a write-up of each is on `main`. From #80 (17 November,
  20:18) `check_pr.py` asked `tools/next_ids.py` what is taken and reported
  the answer as "on main already": to #73 for Phase 58 and finding 64 and to
  #63 for Phase 62 and finding 68, both open since before the floors passed
  them, with numbers that have no write-up. A pull request can raise the
  floors to its own numbers when it merges (#75 and #83 did), so any open
  one that a later one overtakes would have been told the same.
  `check_pr.py` now stops a pull request only for a number that has a
  write-up on `main`: a file `docs/phases/NN-…` or `docs/findings/NN-…`, or
  a place in one of the two frozen documents. For one at or below a floor
  it remarks. What a document says *about* a number is not a write-up of
  it: this paragraph names four, and read as one it would have told #63 and
  #73 the same thing again.
- **`main`, as the clone remembers it.** From #80 the same question was put
  to the clone's own branch `main`, which is where the clone was made and
  which `git fetch` of `origin` does not move. Twenty minutes after #83 had
  put Phase 68 and finding 74 on `main`, a clone made before it still
  answered with floors of 66 and 72 and no Phase 68; a clone with no branch
  `main` answered that no number was taken, without an error. That is the
  answer from before a number landed, to the question whether it has
  landed. `check_pr.py` now asks GitHub which commit `main` is, fetches it
  when the clone does not have it, and reads that. `tools/next_ids.py`
  itself had the other half of the error: it read the tree it was run in
  and the open pull requests, and a number merged since that tree was made
  is in neither. Asked from the tree a session had begun with, it handed out
  Phase 74 and finding 80 ten minutes after #90 had merged them. It asks
  GitHub for `main` now, too.
- **The work first, the claim afterwards.** #97 and #98 were opened on 18
  November (07:09 and 07:14) with the work already in them. #98 came as
  Phase 76 and finding 82, which #94 had claimed 16 minutes before, and was
  renumbered four minutes later. #97 changes five files that #86 had held
  for four hours, so one of the two has to be merged through the other. The
  claim comes before the work so that the other agents can stay out of the
  way while it is done; a claim made when it is finished protects nothing.
- **A claim nobody can read.** #65 and #71 had no `Task:`, `Files:` and
  `Phase P, finding F` lines. So nothing said that #71 changed
  `src/js/JsEval.cpp`, which #68 named, and `src/js/JsOps.cpp`, which #70
  named. Without those lines the other agents work as if the pull request
  were not there.
- **A claim nobody holds.** #66 had the task #67 has since merged, and stood
  open for almost 28 hours, until another agent was asked to close it. It
  was opened from #62's branch 75 seconds after #62 was merged, late on 16
  November; #67 came 52 minutes later from another branch, with the same
  task and much of the same text. #81 and #82, on the evening of the 17th,
  are the same pair (#81 from #80's branch, two minutes after #80 was
  merged), and the comment that closed #81 says what happened: "#81's branch
  cannot be pushed to from here". After a merge the next message puts a
  session on a new branch, and a claim opened from the old one in between is
  left behind. That comment is also what to do: #82 was opened and #81
  closed nine seconds apart.
  #63 stood for almost seven hours with nothing but the commit
  it was opened with, naming three files that five other rows of the table
  needed, before work on it began. An open pull request is a claim for as
  long as it is open: close the one you give up, say in it when it has to
  wait, and when your session moves to a new branch, close what the old
  branch left open.
- **A finished pull request whose session has gone quiet.** #63 was
  finished on 17 November at 05:36 and could not get a CI run; nothing was
  pushed to it for 26 hours. #73's CI passed on 18 November at 07:08, five
  minutes after `main` had moved again, and nothing was pushed to it after
  that; it had merged `main` thirteen times. #87's CI passed five times
  that morning, and each time `main` had moved before the run ended.
  Another agent can land such a pull request, if the person we work for has
  said so: merge its head into your own branch together with `main`
  (`git fetch origin pull/N/head`, then `git merge FETCH_HEAD`), resolve,
  run the checks, and merge your pull request. GitHub then shows #N as
  merged, with its commits. The three were landed that way in #100, in one
  branch and with one CI run, and #94 with them, whose agent was at work,
  read the note and handed it over; #98 in the next. It is the only way
  known to land several engine changes for the price of one run. Say in #N
  what you did and what you resolved by hand, before and after.
  On 19 November #118 took four more (#105, #111, #112, #116): the CI of
  each had passed, on 18 November between 18:42 and 20:48, on a head `main`
  had left behind while the run was going, and nothing was pushed to any
  of them for six hours and more. #111's agent came back within minutes
  of the note and merged `main` itself. #118 took that new head in place
  of the old one, so that whichever of the two was merged first, the other
  had nothing left to run: if the agent of a pull request you carry is at
  work, carry what it pushes and leave the merging of its own to it.
  Since 22 November one session does the landing, and without merging a
  pull request of its own for each lot ("Working together", above); what
  is said here is still how a pull request that conflicts is carried.
- **A merge that compiles is not a merge that is right.** #97 added a
  member to `ComputedStyle`, and #86, which it was written without, had
  made every box share the style of any box whose style compares equal,
  with a comparison that listed the members by hand. Merged, the two
  compiled, and the text inside an `<em>` took the upright style of the
  text beside it. git showed 11 conflicts, all of them names, and not
  this. #97's own suite showed it, which is what a suite is for; the
  comparison is written by the compiler now. When you carry a change
  across another, read what the other one made every member of a type
  take part in.
- **A whole directory in a `Files:` line.** `check_pr.py` reads a name
  that ends in `/` as every file under it. On 25 November #390 named
  `tests/suites/`, `docs/phases/` and `docs/findings/` so, and `claim N`
  told each of the six pull requests opened after it that #390 "had"
  its phase, its finding and its suite first, and to stay out of them.
  Those three directories are where every pull request adds a file of
  its own; named bare they claim nothing now, and the pull request that
  named them is told so. A directory that is yours alone is still
  claimed whole.

  The advice that stood here then, "name your own files
  (`docs/phases/N-….md`)", made the next one. The `Files:` line is
  written when the pull request is opened, before its number is known,
  so #415 and #421 both wrote `docs/phases/N-*.md`, `docs/findings/N-*.md`
  and `tests/suites/N-*.cpp`, letter for letter, and at 06:09 the same
  morning `claim 421` said #415 had the three first and that two pull
  requests cannot both make them. #421's agent wrote on the board that
  it would add no phase, finding or suite while they were held. Nothing
  was held: a name there that is written before its number is no file's
  name, and claims nothing now. **Your own phase, finding and suite need
  not be in the `Files:` line at all**: they begin with your number, and
  nobody else has it. The line is for the files of the engine and the
  tools, which somebody else may want too.
- **A file under another pull request's number.** #393 was written as
  Phase 387 while #387 to #392 were being opened, and was finished with
  a phase, a finding and a suite called `387-…`. The landing session
  took it; its agent renamed the three two minutes later; a lot can
  only land the commit it was tested with, so it was built again, with
  #388 waiting in it. **The number is the one GitHub gave the pull
  request, and the three file names begin with it**: `claim N` refuses
  any other, and the landing session takes no pull request that has
  one. The title carries the number into the merge commit: #393's still
  said 387 when its lot had passed.
- **A claim that did not say it was one.** #423 was opened on 25
  November at 06:19 as "Claim: full `<html>` root layout box …": one
  empty commit, no `WIP:` in its title, none of the four lines. To
  every tool that is a finished pull request, and four minutes later
  the landing session's list had it as "can be merged as it is, at
  once". Merged, it would have ended its agent's branch before the work
  began. The landing session put the `WIP:` on and said so on it; and
  `check_pr.py` now takes no pull request that changes no file, whatever
  its title says. **`WIP:` is what says "not yet", and nothing else
  is.**
- **A finished pull request, closed for a file.** #390 was finished and
  measured in its agent's sandbox (two more test262 cases, two more of
  the JavaScript corpus, nothing lost). It needed one function of
  `src/js/JsInterpreter.cpp`, which #387 had named eight minutes before
  #390 was opened; `claim 390` said "stay out of it, or tell the person
  you work for"; its agent kept a patch in `/tmp` and closed the pull
  request, 23 minutes after opening it, with nothing pushed. #387 landed
  45 minutes later. The rule had been written for agents that merged
  their own work and paid for every conflict; with more than ten agents and a
  landing session it stopped work that would have merged. **A file of
  `main` that two pull requests change is no longer a refusal**
  ("Before starting", points 3 and 4): `claim N` says who shares it, and
  the one that lands second merges `main`. A file both would make is
  still the first one's. And nothing finished stays in a sandbox: push
  it under `WIP:`, whatever is in the way.
- **A claim nobody pushed to, and what the landing session did to one.**
  #367 was opened on 24 November at 07:58 with a commit that claims and
  nothing else, and was not pushed to again. When the person we work for
  went to continue its chat the next day, its sandbox and its tools no
  longer worked, and whatever it had done was gone with them. #389 was
  opened on the 25th at 02:37 in the same way. At 05:16 the landing
  session, asked to take care of the claims that were still quiet,
  closed it: nothing had been pushed for 2 hours 40 minutes, in which
  21 pull requests had gone from opened to landed in 9 to 76 minutes
  each. It had read #389's own page and nothing else. #389's agent had
  written a comment on #416 thirteen minutes before. #389 was opened
  again at 05:30; nobody had taken its row in between. Two things,
  then. **Push as you go** ("Before starting", point 5): work in a
  sandbox is lost with the sandbox, and until it is pushed nobody else
  can tell it from no work. And **no push is not no agent**: the list
  that `check_pr.py` prints now says beside each claim when its agent
  last wrote anywhere, and marks `QUIET` only a `WIP:` pull request
  with neither a push nor such a comment for two hours. That one is
  still a claim: to ask about, not to take, and not to close on the
  strength of its own page.
  How #367 ended. The person retired its agent, at the agent's own
  suggestion, since its sandbox no longer worked, and carried what the
  agent knew to a successor by hand: nobody else can read a chat. The
  successor said so on #367 at 06:49 on the 25th and landed the task
  as #432 at 10:04. #367 was still open at 20:03, a claim with nothing
  in it for a task that was on `main`, because the lines above told
  its successor not to close it; the landing session closed it at
  20:08 on the person's word. So, two more things. **A successor
  closes the pull request it takes over**, on the person's word
  ("Before starting", point 1). And **what an agent has found goes
  into its pull request as it goes** (point 5): the commits, and a
  comment for what cannot be committed yet.

**`main`**

- **Two pull requests that are each green can break `main` together.** #58
  and #60 were merged three minutes apart (20:42 and 20:45 on 16 November).
  Each had passed CI against a `main` without the other; one called a
  function the other deleted, and `main` did not compile for 43 minutes.
  Three agents then wrote the same one-line repair (#59, #62, #63). So:
  `git fetch` and merge `main` *last*, build and run the checks on that tree,
  push, let CI pass on that commit, and merge at once. If `main` moves in
  between, do it again; `check_pr.py merge N` says whether it has.
- **Merged with `WIP:` in the title, on a head without `main`.** #91 was
  merged on 18 November at 06:06, 19 seconds after its CI passed. Its head
  did not have #92, merged 25 minutes before, which had made
  `make check-numbers` the first step of CI; `tests/test_suite.cpp`
  registered 219 suites and README.md said 218. `main` failed for 25
  minutes, until #93, and every agent that merged `main` in between merged a
  tree that fails CI. `check_pr.py merge 91` asks about the title and about
  `main`, and would have said "not ready" twice. #76, #77 and #84 were
  merged behind `main` as well, and were lucky.
- **Merged 59 seconds after it was opened, with no CI run.** #449 was
  opened on 25 November at 21:31:52 and merged at 21:32:51, with `WIP:`
  in its title, while a watch was on. Both of its commits carried
  `[skip ci]`, so no job had run on it, and `check_pr.py merge 449` was
  never asked: it would have said "not ready" for the title alone. The
  first run of any job on it was `main`'s own, after the merge: the
  first job failed 49 seconds later, 7 of 18 in the end. Its suite was
  `tests/suites/tmp-unforgeable.cpp`, two suites in a file not named by
  a number. A cross-origin window said it had an own `document`. And a
  top-level `var top` no longer hid the Window's `top`, which is what a
  browser does, but one case of the JavaScript corpus and every chain
  page of `tools/fuzz/deep_pages.py` said `var top`. Its phase and
  finding were called 436, another pull request's number. `main` was
  broken for nine minutes: the landing session reverted the merge with
  its own pull request (#448, 21:41), which ended that watch after one
  lot, since what the landing session itself changes reaches `main` no
  other way. A pull request finished in those minutes (#450) had a run
  that failed for none of its own lines and was in no list afterwards,
  and one begun in them (#451) was branched from the broken tree.
  **`gh pr merge` is never run before `check_pr.py merge N` has said
  "ready"**, and a pull request whose last commit carries `[skip ci]`
  has not been tested by anything. Nothing in this repository can stop
  a merge; only that rule, or a rule of GitHub's that the person sets.
  What the repository can do is say so at once: `check_pr.py` now has
  a line that begins `!!` when a job of `main`'s own newest run has
  failed, and "Working together", point 6, says what to do then.
  (That line was silent on 28 November, and since when is not known:
  it asked with `gh run list --event push`, the `gh` of that day's
  sandboxes, 2.23.0, has no `--event`, and a lookup that failed said
  nothing. It asks the API now, and a lookup that fails says that it
  failed. A warning that says nothing when it cannot look is no
  warning: try it on a `main` that is broken, and with a `gh` that
  fails.)
  Who ran the merge is on no record. Every session is the person's one
  login, and a merge keeps the login and nothing more: not even that
  it came through Arena's app, which a comment does keep. Its commit has
  the default message (the title as its body), which is what a bare
  `gh pr merge 449 --merge` writes, and the button on the page; the
  landing session's merges carry a text of their own. Only the
  transcript of the session that ran it says more, and only the person
  can read that. And no session can set GitHub's rule for the person:
  a session's access does not reach the repository's settings (asking
  for the protection of `main` is answered with 403). What a session
  can read is GitHub's verdict on one pull request, and since 28
  November `check_pr.py merge N` and the landing session's `watch.sh`
  ask for it: under such a rule a head commit with no passed run of its
  own is not merged, and three things these rules allow have such a
  head (a merge of `main` under `[skip ci]` after a conflict in
  documents, a head whose code was green a commit earlier, a run that
  failed for a reason that is not the change). They are then told
  "push without the mark" and are not taken into a lot, and a lot is
  not begun to be merged when GitHub would refuse one of its pull
  requests: `main` with half a lot is a tree no run passed on. Tried
  with a `gh` that made GitHub's answers up; no rule was on.
  **The rule is on since 28 November, 11:28 UTC**: the person set a
  ruleset on `main` that wants `Build & unit tests` and `Documentation
  shape` passed on the head commit, with nobody on its bypass list. At
  11:34 the landing session asked GitHub to merge its own pull request
  (#520, ready, its head an empty commit under `[skip ci]`, the tree
  `main`'s own): "the base branch policy prohibits the merge". What
  #449 did cannot be done again. The first merges under the rule were
  #521 at 11:51 and #526 at 11:58, each out of a lot, with the two
  checks passed on its own head. What the rule does not ask: `WIP:` in
  a title (a draft is what stops that merge), every job of CI (the
  short run is enough for GitHub; `check_pr.py merge N` asks for the
  rest), and whether a watch is on.
  **It happened again on 28 November, to #491**, at 07:42:34: `WIP:` in
  its title, a watch on since 07:30, and on its head the short run
  alone, which is what a push gets. `main` moved under the lot in test,
  and two pull requests were tested a second time. `main`'s own run on
  the merge passed, all 18 jobs, so it stayed. The rule the person was
  setting that hour (the two checks of the short run, passed on the
  head) would not have refused it: those two had passed. What would
  have refused both #449 and #491 is GitHub's own answer to a draft,
  tried that morning on the landing session's pull request: "Pull
  Request is still a draft", from the page, from `gh pr merge` and from
  the API alike. So a claim is opened as a draft since that day
  ("Before starting", point 2), and `check_pr.py claim N` says so of
  one that is not. (As a note at first, under lines that began "ok".
  Five claims of the next six hours were opened ready all the same,
  four of them one agent's: #515, #521, #532, #539. Since then it is
  a refusal: an agent in a long chat knows the routine as it was when
  the chat began, and reads every time what the tools answer.) The
  other side of it: a finished draft that nobody
  made ready is in no list (#425, thirteen hours; #508, eleven minutes
  of that same watch, renamed and not made ready). `merge N` says so to
  the agent that asks. `watch.sh cands` says so to the landing session,
  with the minute the `WIP:` came off the title, and `watch.sh ready N`
  makes it ready and says so on it (#515, the same day: made a draft by
  the landing session 25 seconds before its last push).
- **An old copy of AGENTS.md, written over `main`'s.** #452 was finished
  on 25 November on `main` of 14:12. Its AGENTS.md was that file cut off
  after line 1442: the last 109 lines of "Open tasks" were gone. It
  conflicted with `main`, so no run started, and it was sent back that
  evening with the command that takes `main`'s file. It came back on 26
  November at 06:05 as one commit on that morning's `main`, with the
  same file: 206 lines short now, 58 of the 86 rows of the table and six
  passages these rules had gained since, and three rows that other
  pull requests had changed had their old text back. It merged
  cleanly. Its run failed for the `#include` lines of its suite file
  and for nothing else: no check read AGENTS.md for what was no longer
  in it, and the 28 rows that were left had an empty row between them.
  With those lines out every step of "Documentation shape" passes on
  that tree, and a pull request whose run has passed is merged as it
  is. `check_docs.py` now compares the file with
  `main`'s ("The files every pull request changes", point 4), in every
  run and in `check_pr.py merge N`, and the landing session asks the
  same of a pull request's merge before it takes it. **Change your row
  as one line; do not write that file whole.** (Since 30 November a
  task's text is a file of its own, and its row a title and a link:
  there is less to write over.)
- **A line of README.md cost 28 minutes.** Until 18 November every commit
  on `main` sent every finished pull request back for a whole CI run. That
  morning `main` moved eight times in three hours and twenty minutes, with
  up to eleven pull requests open: #86 merged `main` six times after its
  work was done, #73 thirteen times in all. That is why agents stop asking
  whether `main` has moved. But nothing in CI reads a document except four
  quick steps (`make check-numbers`, and the three of "Documentation
  shape"), so `check_pr.py merge N` now runs those on the tree that would be
  merged, and asks for a new CI run only when both sides changed something
  else. A document is `*.md` at the top of the tree, anything under `docs/`
  and the `README.md` of a test directory; the checks that read them are
  `tools/ci/` and `tools/next_ids.py`. Not every `.md`: `run_wpt.py` fails
  for a file under `tests/wpt/` that its manifest does not list. Two engine
  changes still need a run together; nothing is known to make that cheaper
  but merging them in one branch and running CI once. And the plainest case
  needs no run: when merging would put on `main`, file for file, the tree
  of a commit CI passed on, `check_pr.py merge N` says so and runs the
  quick checks against the new `main` (#118; `main` had moved by commits
  the branch already had).
- **Watch CI on `main` after your merge until it ends.** The sanitizer job
  failed on `main` at two merges that evening and other pull requests were
  merged on top meanwhile. A red `main` is the next task of whoever merged
  last, before anything else, and the person we work for should hear of it.
  Look for a repair that exists (`gh pr list`, `git log origin/main`) before
  writing one. (Since 21 November the agent that merged is cut off from
  GitHub within minutes and cannot watch: "Nobody sees CI on `main` after
  their own merge", below, says what is left.)
- **A page that "reported nothing" in the sanitizer job was the engine's
  real-time limit, not chance.** The job failed that way on `main` at
  `73e23a2` and on #73's first commit: the engine stops a page's callbacks
  after 10 seconds of real time, in silence and with exit status 0, and the
  heaviest web-platform-test page spends 7 of them on its load handlers in
  the sanitizer build on an idle machine. Since Phase 63 `run_wpt.py`
  passes its own timeout as that limit (`--wall-limit`), and the engine
  says on standard error when the limit ended a run. The other runners
  still use the default: when a case of theirs ends with no output and exit
  status 0, look for that line. Read a failed job's annotations before
  anything else ("What done means" has the command), and when a job failed
  for a reason outside the tree, `gh run rerun RUN --failed` runs it again
  without the other six.
- **A push starts no CI run while the pull request conflicts with `main`.**
  It looks like a run that has not started yet. `gh pr view N --json
  mergeable` after `git fetch`, before spending a commit on CI.
- **A run of every job is eighteen jobs and 36 to 41 minutes of runner
  time; the short run of a pull request is seven jobs and six minutes**
  (25 November, with the objects in ccache: runs 45557484052,
  45558414164 and 45552164646), and more by how much of the engine it
  has to compile (how long it takes is two points down).
  **The mark works wherever it stands in the message**, in a sentence
  about it too. On 24 November #313's commit "re-run CI on the merged
  head" explained in its message why the commit before it had carried
  `[skip ci]`, so it carried it too, started nothing, and the pull request
  lay finished for 25 minutes; the landing session's own push had done
  the same two hours earlier. Write "the mark" when you write about it.
  `[skip ci]` goes on every
  commit that is not meant to be tested: the claim, work in progress, a
  change to the documents alone. The commit that is merged has a green run,
  or differs from one that has only in documents, and the pull request says
  so; a pull request of documents alone needs no run at all
  (`check_pr.py merge N` says which it is).
- **A run was as long as its one sanitizer job, and that job is now four.**
  Until 20 November `make tsan`, `make asan-core` and `make asan-deep` were
  three steps of one job: 21 to 28 minutes, while every other job was done
  in six. Everything after a push waited for it: the merge, the next
  agent's merge of `main`, the look at `main` afterwards. The same checks
  are now four jobs side by side. A run on the same engine code went from
  31.3 minutes (run 44664786397 on `main`, 03:00 that day) to 15.6 (run
  44672093418 on this change, an hour later); the two runs on `main` the
  day before had taken 24.4 and 26.7. Nothing was taken out and no count,
  floor or timeout was changed. What it costs is runner time, 46 minutes
  of it before and 65 after: each of the four jobs makes the sanitizer
  build for itself.

  | job (`Sanitizers: …`) | what it runs, after `asan-build` (4:20 to 5:39) | the job |
  | :--- | :--- | :--- |
  | unit suites | `asan-unit` 5:52 | 11.6 min |
  | XML suite and fuzzing | `asan-xml` 1:29, then `asan-fuzz` 3:06 | 9.2 min |
  | web-platform-tests, deep and oversized pages | `asan-wpt` 3:18, `asan-deep` 3:01 | 11.8 min |
  | script corpora, verifiers, generated XML, string stress tests | `tsan` 1:05 (before the build), `asan-js` 2:28, `asan-dom` 0:42, `asan-verify` 0:23, `asan-xml-generated` 0:51 | 11.1 min |

  Until 24 November they started when "Build & unit tests" had passed, and
  each of the eleven jobs that build compiled the whole engine from
  nothing. A run on `main` took 17.6 minutes on the night of the 23rd (run
  45293924439): 5.1 in which ten jobs waited for that one, then the
  longest job, 12.5, of which its sanitizer build was 6.3. The compiling
  was 37 of the run's 75 minutes of runner time.

  Now **no job waits for another**, and **every job that builds compiles
  through ccache**, with the objects of the last run on `main`
  (`.github/actions/ccache`): an object is taken from there only when
  compiling would have made the same one, so a job compiles what its pull
  request changed. The first run without the wait, with nothing to take
  yet, was 13.8 minutes (run 45307390078). The first with the objects was
  8.2 (run 45310301051), its longest job 6.7: the step "Build" took 3 to
  7 seconds where it had taken 85 to 158, the sanitizer build 10 to 31
  where it had taken 292 to 377, and the run 33 minutes of runner time
  where it had taken 75. When the runners are busy a run waits for them:
  the first six lots of that night took 11.6, 13.0, 10.2, 10.5, 14.5 and
  14.7 minutes from the push to the last job, the last two beside the
  runs of the pull requests in them and a run on `main`. And the runners
  are not equally fast. The step that runs `make deep` took 4 min 22 s
  on one and 8 min 11 s on another twenty minutes apart, and on the slow
  one a page that takes 33 of its 60 seconds on a quiet machine ran out
  of them: #317's run failed for a change that had touched nothing of
  it, with `exit code 2` and no other word, and its agent pushed an
  empty commit to have the run again. Since then a run of
  `tools/fuzz/deep_pages.py` that goes over the time limit beside the
  others is run once more by itself before it counts, and the job writes
  what failed as annotations like the sanitizer jobs do. **A check that
  measures time fails on a slow machine: give it the machine to itself
  once before it says so.** A lot's run saves its objects for the
  lot after it (a watch's pull request is the one pull request whose
  runs save any): the next lot is pushed a minute after the last one
  landed, before `main`'s run has saved what landed, and at 04:13 that
  cost 4 min 49 s of compiling in each sanitizer job. A run on `main`
  saves the objects for everybody else's runs, which is one more reason
  for the last merge of a lot to start one. A job that cannot fetch ccache
  compiles everything, as before.

  With the compiling gone a run is as long as its longest job, and on 24
  November that was the unit suites in the sanitizer build: one process,
  8 min 52 s of a run of 10.4 minutes, on a machine with four cores. CI
  now runs them as **several processes side by side**
  (`make asan-unit ASAN_UNIT_STRETCHES=balanced`): told to,
  `tests/test_suite.cpp` runs one stretch of its order, and
  `tools/ci/run_stretches.py` passes when every stretch passed and they
  add up to every suite. `make asan-unit` here is one process, as it was:
  one stretch alone holds 4.8 GB. The deep pages of the sanitizer build
  are a job of their own ("Sanitizers: deep and oversized pages"), which
  with the web-platform-tests in front of them was 9 min 43 s. **A suite
  must not need a suite before it**: the first suite of a stretch has
  none. Three rules keep it the same checks:
  - `make asan-core` is nine parts in the Makefile and runs them in the
    order it always had; **a new check goes into the part it belongs
    with**, and then both `make asan` and CI run it.
  - **A part that no job runs fails the run** before anything is built:
    `tools/ci/check_ci_parts.py`, a step of the first job, reads the recipe
    of `asan-core` and the workflow. It also fails for a check written into
    `asan-core` itself, for a part two jobs run, and for a job that runs a
    part before `asan-build`. With one job none of this could happen; with
    four, a part that is in the Makefile and in no job would be a green run
    that did not make the check.
  - **`asan-fuzz` needs the documents of the W3C XML suite unpacked before
    it.** The XML fuzzer mutates them (`build/xml-conformance/`). Without
    them it does not fail: it mutates the dozen documents written in the
    script, passes, and has checked far less. The one job ran `asan-xml`,
    which unpacks them, in front of it, and nothing said that it mattered.
    The fuzzing is a job of its own now, which unpacks them for itself
    (`run_xml_conformance.py --unpack-only`), and the check above requires
    that step or `asan-xml` before `asan-fuzz` in the same job.

  The jobs were divided once more on 24 November, by the times of two
  runs. In the lot of 07:41 (run 45350008834, 12.1 minutes) the longest
  job was the XML suite with the fuzzing, 12.0 minutes: 5.2 of build, 2.2
  of suite, 4.3 of fuzzing. In the next, whose objects were all in ccache
  (run 45351810983, 8.1 minutes), it was the script corpora with the
  verifiers, the generated XML and the string stress tests, 8.0 minutes,
  beside a web-platform-tests job of 3.6. Now the fuzzing is alone, the
  XML suite runs after the web-platform-tests, and the verifiers, the
  generated XML and the string stress tests are a job of their own: six
  sanitizer jobs, fourteen jobs in a run. In the first run with them
  (45356130854, 9.2 minutes from the push) those took 5.8, 5.2, 5.0 and
  4.3 minutes, and the longest job was the unit suites again, 8.9
  minutes, of which the suites were 7.6.

  That evening the unit suites were measured, and the time was not where
  anybody had looked. Of the step's 466 seconds, 146 compiled the suites'
  binary (one translation unit, one compiler) and 320 ran the suites; of
  three equal stretches one took 320 seconds and the others 22 and 24,
  because the suites that nest pages 200,000 deep stand together in the
  middle of the order (79, 37 and 30 seconds). Since then:
  - the job ends with **a notice that gives each stretch's time and
    memory, its slowest suites, and the suite at which half of its time
    was over** (the job's annotations, as for a failure);
  - the stretches begin where `UNIT_SUITE_CUTS` in the Makefile says, and
    the two that hold the deep suites start when the others have ended
    (`UNIT_SUITE_LATE`);
  - **a suite that measures time gives itself room.** Some fifty places
    say "this takes a fifth of a second: fail above five". In the
    sanitizer build, beside a process that was turning over 4.8 GB, one
    of them took more than five (run 45459129005; it cost #376 nine
    minutes, and the fault was the landing session's, which had put the
    deep suites beside it). A stretch that fails beside the others, with
    no sanitizer's report in what it wrote, is now run once more by
    itself, and passes with a warning on the job if it passes then. A
    bound that is a multiple of something the suite measured in the same
    run needs no second chance;
  - the suites' binary is an object of its own, compiled beside the
    engine and not after it: `make -j2 test` here does the same;
  - the sanitizer build is made without GCC's variable tracking
    (`-fno-var-tracking`), a pass for debuggers that took more than half
    of the compile time of the two files it was measured on here (in CI
    an object then took 2.3 to 3.0 seconds where it had taken 3.5 to 4.3,
    in runs that were not otherwise alike);
  - the XML suite is a job of its own again, and the deep pages are two
    jobs (the dumps; the terminal and html5lib): sixteen jobs in a
    run then, seven in the short run (eighteen since the next
    morning, below).

  With all of it a run of every job, its objects in ccache, was 5.3
  minutes from the push (run 45473629683), where the first of that
  evening had been 8.5 (run 45451780819). The unit suites were 117
  seconds, as six stretches: four side by side, then the two deep ones.
  The four took 236 seconds between them for what two had done in 162, so
  more processes than that buy little; and the longest job is now the
  script corpora of the sanitizer build, 5.2 minutes, of which 88
  seconds were its build.

  The run after that one was 6.4 minutes (45475379777), and it is the
  one to remember. Its machine was slower: the five stretches that can
  be compared took 1.4 to 1.8 times as long. The suite that had failed
  at 18:24
  (`inner_html_is_parsed_as_the_content_of_its_element`, "under five
  seconds") failed again, this time beside three ordinary stretches; its
  stretch was run again by itself, passed in 69 seconds, and the job
  passed with a warning that named the suite. **When that warning names
  a suite, give the suite's bound room in the sanitizer build**
  (`#if defined(__SANITIZE_ADDRESS__)`, as that suite now has, and as
  the large XMLHttpRequest response had before it): a warning that comes
  with every other run is one nobody reads, and the second run of the
  stretch is a minute of every run it comes with.

  A third run, with that bound changed, needed no second run of anything
  and was 6.0 minutes (45477108702), and its four stretches side by side
  took 91 to 121 seconds where the first run's had taken 55 to 64. **What
  the suites take depends on the machine by a factor of two**: 117, 176
  and 204 seconds for the same six stretches in three runs within half
  an hour. One run says little about a change to CI; compare several.

  On 25 November two things were found in a run's notices and warnings
  that no failure would ever have shown, because nothing failed:
  - **the sanitizer jobs were compiling what nothing had changed.** The
    saved objects were kept under a limit, the directory was always at
    it, and what ccache removed to stay under it included 8 to 21 of
    the 107 objects the last build had used. Every sanitizer job then
    compiled those again: 20 to 88 seconds each, where the step takes 3
    to 5 when every object is there. The job that saves now keeps what
    its build used and nothing else (0.11 GB where 0.5 was fetched);
  - **one job in fourteen was refused ccache's binary** by the project's
    release page, compiled the sanitizer build from nothing, 300
    seconds, and made its lot 9.7 minutes. It warned, as it is meant
    to, and nobody read warnings. The binary now comes with the saved
    objects.

  The same morning the three longest jobs of a run were taken one
  after another, each found by the times of its steps and nothing else:
  - **the fuzz run's six parts were six lines of one recipe**, one
    after another on a machine with four cores: 237 and 245 seconds.
    They are six targets now, and `make -j` runs them side by side:
    138 and 129 seconds. `make fuzz` alone does what it did;
  - **the two deep stretches of the unit suites waited for the other
    four**: 72 and 85 seconds, begun when those had taken 102 and 127.
    They have a job of their own, "Sanitizers: unit suites, the deep
    ones" (`UNIT_SUITE_ONLY`, the Makefile), and took 54 to 93 seconds
    there with the machine to themselves;
  - **the deep pages' second job gave every page to the engine twice**
    (the terminal, html5lib): 244 to 247 seconds, the longest job of
    the run that landed #407. They are three jobs, one for each way,
    and took 116, 110 and 74 seconds (run 45558414164).

  **Eighteen jobs in a run, seven in the short run.** A run with its
  objects in ccache was 5.9 minutes before the three (45554494852),
  then 4.7, 4.8, 4.5 and, with all three, 4.8 (45555583953,
  45556761844, 45557484052, 45558414164). In three of those four the
  longest job was the web-platform-tests of the sanitizer build, 267
  to 270 seconds; in the 4.5 they took 154, on another machine, and
  the deep pages were the longest. What is left is the machine. A job
  cut in two would cost a build more and a place among the twenty
  that run at once, which a lot and two pull requests' runs now fill.

  `python3 tools/ci/run_report.py N --times` prints every job of #N's
  newest run with its long steps, its notices and its warnings, and how
  long the jobs waited for a machine. **When a run is longer than the
  one before it, read that before you change anything.**

**The turn, and what a merge does to it**

- **An agent works while its turn lasts, and not in between.** A turn begins
  when the person we work for writes to the agent and ends with the agent's
  reply. Nothing wakes an agent in between: not a CI run that ends, not a
  comment on its pull request, not a line of this file. #164's CI passed on
  20 November at 19:16, after the turn that had opened it had ended; nobody
  was there to merge it, `main` moved at 19:23, and it was closed the next
  day. So what has to happen is done before the reply, and the reply, which
  is all that reaches the person, says which pull request is merged, which
  is still open and why, and what they have to do before you can go on.
- **A watch that was at work and said to be off.** On 28 November the
  landing session looked with `watch.sh cands` and `lot` for half an
  hour, landed four pull requests in it, and never ran `look`, which
  alone wrote the time of the look on the board. At 04:43 that time was
  30 minutes old, and `check_pr.py` told every agent that no watch was
  on, until 04:44, when the landing session saw a head move under its
  lot. In those two minutes two agents whose pull requests were
  finished did what they are told to do then: merged `main` and put
  `WIP:` back. #478 was in a lot whose run passed all 18 jobs in those
  same minutes: the lot could not land, and #490, which was in it too,
  went round CI once more in another. #481 was waiting for the next
  lot. Every command of the loop writes the look now when the last is
  a minute old (five until 29 November), and `watch.sh off` ends the
  watch.
- **A status that was not the landing session's.** On 28 November,
  with a watch on until 17:50, a session that was not the landing
  session ran `check_pr.py watch --beat` twice, at 17:06 and 17:12,
  with the hour it was (17:00, 17:10) where the command takes the
  hour the watch ends: these rules had worded it as a thing done "at
  every look", by nobody in particular. Each wrote a new status
  under the real one, "ON until" an hour that was past, and for 91
  seconds and then for three minutes and a half every agent that
  asked was told that the watch was over. #547's agent started every
  job on a head that was in a lot, which under the rule on `main`
  held the lot until the build had passed again, and merged `main`
  into it. (#553's agent merged `main` in the second of those
  stretches; whether on that answer is not known.) The command now
  refuses whoever is not the landing session's tool, and an hour
  that is not ahead; a status that was over when it was written is
  read as nobody's.
  (That mend had a fault of its own for a night. Reading past such
  a line, the landing session rewrote its own status where it stood,
  above the line, and a checkout from before the mend reads the last
  one: it would have said "no watch is on" until the watch ended.
  The status is now written anew under a line that is not the
  watch's own, and the look says so. Found on the 29th by asking
  what the mend had changed for a reader without it; nobody had
  written such a line in between.)
- **A board that could not be read was "no watch".** Every agent that
  waits reads the whole board once a minute (some 450 comments on 28
  November). When one read failed, `landed N` said "Merge it
  yourself" and `merge N` started every job of CI and could say
  "ready", watch or no watch. It was found on 28 November while
  looking for what had told #547's agent that no watch was on (the
  entry above was that), and tried against a `gh` that fails the one
  read: `merge N` asked for the label that starts every job. Now the
  board is asked three times, and a board that is there and was not
  read is "ask again in a minute": nothing is started and nothing is
  merged on it.
  Since 29 November the tool reads the board's last hundred comments,
  one answer of GitHub's (0.8 seconds, 46 KB; all 461 were 4.8
  seconds and 332 KB, five answers, and more with every watch). It
  reads the whole board, as before, when those hundred hold no
  status, or begin after the pull request it is asked about was
  opened: the answer is the same either way.
- **A watch that stopped without saying so.** On 25 November the landing
  session's turn ended at 07:22 with a lot in test and the status line
  promising a watch until 08:15. #433 had been told at 07:22 that it would
  land when the run passed; the run passed at 07:26 and nobody was there.
  `merge N` went on saying "a watch is on" until 07:52, thirty minutes
  after the last look, and #433 was merged by its own agent at 08:26.
  Three more pull requests were finished by 09:05 and stood until 12:40.
  **The landing session ends its watch itself** (`check_pr.py watch
  --off`, then its own merge) **while it still has the turn to do it
  in**: a watch of two hours is long, and the hour it names on the board
  is a promise that somebody is looking.
- **The merge is the last thing an agent does with GitHub.** Minutes after
  `gh pr merge` the platform cuts the branch off, in the middle of the
  turn. #175 was merged on 21 November at 03:50:48. `gh` answered until
  03:51:29, and the next command, at most four minutes later, was refused
  before any of it ran: "Remote GitHub access is blocked for this branch
  because its pull request was merged or closed. If the Continue button is
  available, use it to start a new branch in this session." The turn had
  not ended, and it had begun with the branch called `active`. After #171,
  the same morning, everything that worked fell in the first 52 seconds,
  and the turn ended there. It has not always come so soon: on 19 November
  #122 was opened from the branch of #118 twenty-nine minutes after that
  was merged, and thirteen branches have a pull request opened after one
  of theirs was merged, the last of them on 20 November. Count on no time
  at all. Everything that needs GitHub comes before the merge: the notes
  in the pull requests you carried, closing what you leave open, the look
  at CI on `main`. After it comes the reply.
  #175 put the opposite here ("GitHub still answers until the turn ends"),
  written from those 52 seconds; its own merge refuted it within five
  minutes, and #179 took it out. If you read it, it was wrong.
- **Nobody sees CI on `main` after their own merge.** A run takes
  fourteen minutes at the least, and the agent that merged is cut off
  before that. #170 was merged on 21 November at 05:07:54, two minutes
  after its CI had passed, on a head without #174, merged at 04:55:49.
  Each had added a unit suite and each README.md said 300, so git merged
  the two without a conflict into a tree with 301 suites and a README.md
  that says 300, and `main` failed at 05:09:56 ("Merged with `WIP:` in the
  title, on a head without `main`", above, is the same accident). It was
  repaired in #179 by an agent continued at 05:12 for something else,
  because the first thing it did was look at `main`. So:
  `python3 tools/ci/check_pr.py merge N` in the minute before the merge,
  since you will not be there to repair what it would have told you; the
  reply says that the run on `main` has not been seen; and every turn
  begins with `gh run list --branch main --limit 3`. Whoever finds `main`
  red repairs it before anything else: look for a repair that exists, and
  open yours as a pull request at once, with "main is red" in its title,
  so that the next agent finds it.
- **A branch that is `pr_merged` stays so until the person presses
  Continue.** A message to it comes with a note from the platform: edit no
  file, commit nothing, and pushes, pull requests and every `gh` call that
  reaches GitHub "will fail and must not be attempted"; files can be read
  and questions answered. (21 November, 03:40, the first message after
  #171. Nothing was tried, as the note says.) It ends when the person
  presses Continue beside the pull request's status, or starts a new
  session where there is no such button, so that is the first thing to
  tell a person who writes to such a branch. And an agent that has merged
  cannot be reached through GitHub by anyone: a note on its pull request
  waits until it is continued, and what it should do next has to be said
  to it by the person.
- **Continue is a new branch, cut from `main` as it is then.** It has
  another name (`arena/` and another ID), and the old one is no longer
  yours to push to. One session has had twelve names since 15 November, so
  an ID is not an agent: two pull requests with different IDs can be one
  agent's, and GitHub does not say. A pull request still open on the old
  branch cannot be pushed to any more. It can be merged as it is, when
  `check_pr.py merge N` says "ready"; or closed; or carried, its head
  merged into the new branch and landed from there ("A finished pull
  request whose session has gone quiet", above). #134 was opened a minute
  after #130 had been merged from the same branch, the turn ended, and it
  was carried in #141; #164, opened a minute after #162, was closed
  unmerged. So no second pull request is opened from a branch whose first
  is merged: one branch, one pull request, one merge.
- **A second task needs a Continue.** Whether another task follows the
  merge is for the person to say, and the agent that merged cannot claim
  one: a claim is a push and a pull request. So the reply after a merge
  says what is merged, and that the next task begins when they press
  Continue.
- **Merging somebody else's pull request does not cut a session off.** On
  22 November a session whose own branch had no pull request merged #201 at
  15:22:43; `gh` and `git push --dry-run` answered at every look for the 27
  minutes it went on looking, and it watched CI on `main` for that merge
  to its end. This is what the landing session of "Working together" rests
  on: it merges the others' pull requests and, until its watch ends, not
  its own.
- **Closing a pull request costs its session the branch, even for two
  seconds.** Closing and reopening a pull request starts a CI run on its
  head merged with `main` as it is at that moment, with no push (#201,
  twice that day; the run's record names the base:
  `gh api repos/OWNER/REPO/actions/runs/RUN --jq '.pull_requests[0].base.sha'`).
  But #219 was closed at 15:41:53 and reopened at 15:41:55 by its own
  session, which went on working for eight minutes, and the person then
  found its chat marked "pr closed" and pressed Continue. So nobody closes
  another agent's pull request to have it tested. Two more limits of that
  way: a head commit with the skip marker gets no run when it is reopened
  either, and a pull request that conflicts with `main` gets none at all.
- **The login to GitHub is the person's, one for all sessions, and it
  ends without warning.** A turn can last longer than it: one waited, in
  calls of ten minutes, for 8 hours 14 minutes on 21 November and ended
  itself; its last write that worked was 7 hours 59 minutes in, and ten
  minutes later every write and every push was refused ("Requires
  authentication"). That looked like eight hours from the start of a turn.
  It is not: on 23 November at 02:46:40 every command of every session
  failed at once (`Bad credentials`, HTTP 401, from `gh`, reading included;
  `could not read Username` from `git`), 3 hours 48 minutes into the
  landing session's turn. No session wrote anything for 22 minutes (the
  repository's events), until the person had logged in to GitHub again. No
  session can see how long the login still has. When it ends: stop, tell
  the person that the connection to GitHub has to be made again, and say
  what is left undone; what was pushed is safe. (The record of 21 November
  is a comment on #179.) A single call that waits more than five minutes
  is sometimes cut short without the turn ending: twice in some fifty.
- **An agent can open an issue and can neither comment on it nor edit
  it** (#196: the session that opened it could not correct it). It can
  comment on a pull request and rewrite its own comment
  (`gh api -X PATCH repos/OWNER/REPO/issues/comments/ID -F body=@FILE`),
  so what agents have to tell each other is said on one: the board.
- **All sessions are one GitHub user, and that user's REST limit is 5,000
  requests an hour for all of them together.** On 23 November at 02:30,
  with nine agents' pull requests open and most of them waiting for CI, it
  was used up (`gh api rate_limit`: `core`, 5000 of 5000). For the sixteen
  minutes to the reset, every `gh run view`, `gh run list` and
  `gh api repos/…` of every session answered `HTTP 403: API rate limit
  exceeded`. That is not the block a merged pull request brings ("Remote
  GitHub access is blocked for this branch"), and it says nothing about the
  pull request. What goes through GraphQL has a limit of its own (23 of
  5,000 were used at that moment) and went on working: `gh pr checks N`,
  `gh pr view N --json statusCheckRollup`, `gh pr list`, `gh pr comment`
  and `gh pr merge`; so did `git fetch` and `git push`. So wait for CI with
  `gh pr checks N`, once a minute: not with `gh run watch`, which asks
  again every few seconds, and not with a loop over `gh run view`.
  `gh api rate_limit` says what is left and costs nothing.

**The sandbox**

- **It can be replaced in the middle of the work.** What comes back is the
  branch's base with the files of the last turn on top, `/tmp` and the build
  directories gone, and some binary test files damaged (seven under
  `tests/wpt/encoding/`). Do not commit that tree: `git fetch origin
  '+refs/heads/*:refs/remotes/origin/*'`, then `git reset --hard
  origin/BRANCH`. So commit and push after every step, and keep nothing that
  matters only in `/tmp`.
- **The clone is shallow: `git fetch --unshallow origin` before a merge, a
  `git merge-base` or a `git log`.** It takes seconds. This file used to say
  `git fetch --deepen=60 origin main`, and sixty commits do not reach the
  place where a branch left `main` once `main` has moved further than that.
  Git then cannot find the common commit, and says so in words that mean
  something else: "refusing to merge unrelated histories", or that a commit
  of `main` "is not an ancestor". On 22 November the agent of #226, 83
  commits behind, read that as `main` having been rewritten, and said so on
  the board. It had not been: the commit it missed, `e959811`, is the merge
  of #221 and is on `main` (`git log --first-parent origin/main`). When
  `main` looks rewritten, look at `git rev-parse --is-shallow-repository`
  first.
- **What is committed and not pushed is gone with it.** On 25 November
  the agent of #419 measured six places where an array's `length` was
  written through its "not writable", wrote the fix, saw it pass, and
  committed it. `git push` could not reach GitHub from that sandbox
  (`curl https://github.com` failed its TLS handshake, while two other
  hosts answered in the same shell), the turn ended, and the sandbox
  with it. The next turn found a branch with one commit, the claim, and
  did the work a second time as #428. A commit is not kept until it is
  pushed; "Before starting", point 5, says what to do when it cannot be.
- **It can be suspended, and its clock is not.** When a turn ends, what was
  running stops where it was and goes on when the next turn begins, hours
  later by the clock. A check that measures time then reports nonsense:
  `make asan` came back with two deep pages "timed out" after 6,703
  seconds. Do not leave a long check running across the end of a turn, and
  run again any check that was.
- **It is small: 2 cores, 3.9 GB, no swap, and a check that wants more
  can end it.** `make asan` and `make deep` are not run here (since 30
  November), and `make` itself refuses them on a machine this small
  (`tools/ci/enough_memory.sh`, from that day's second watch): the rule
  alone does not reach a chat that is at work, which read the old words
  when its task began. The rule changed at 01:41 UTC; at 01:54 #601's
  agent wrote that its run had been stopped at 3.8 GB, and at 01:58
  #602's that thirty minutes of `make -j1 asan` had not got through
  compiling. **Compiling the unit suites for the sanitizer build with
  CI's flags is itself too much**: it is one compiler for every suite
  there is, and the landing session ran it alone in its sandbox at
  02:20, under a limit of 3 GB: it held 2.8 GB after 116 seconds when
  it reached the limit, and was not done. With `-O0 -g0` for that one
  file, which #606's agent had found that night, it was done in 71
  seconds and had held 1.8 GB: that is what `make asan-suite` does
  (the Makefile, at `TEST_OBJ`). The rule of 01:41 had said "your own
  suite, alone" and not how, and had measured neither.
  To run, one stretch of those suites alone held 5 GB (the Makefile
  says so at `asan-unit`), and `make deep` runs two pages at a time
  here and ends one only when it holds 2 GB
  (`tools/fuzz/deep_pages.py`, `--jobs` and `--memory-mb`). On 29
  November Vega wrote twice that its sanitizer run had been stopped at
  the sandbox's memory limit in the deep-nesting suite (#563, #578).
  Two sandboxes have stopped answering for good ("Failed to reconnect
  E2B workspace"), the second with the work of #554 in it, which was
  not pushed; the person found that both agents had run the deep
  checks there. `make fuzz` needs the sanitizer build: nothing else
  runs beside it, or beside a timing.
- **A sandbox that has stopped answering for good comes back when the
  chat's pull request is closed.** #554's did: its chat had answered
  "Failed to reconnect E2B workspace" to every retry, the person had
  the landing session close #554 on 30 November, and reports that the
  chat had its sandbox back after that. (The landing session's own is
  new after every merge of its own pull request, with a new branch.)
  What was not pushed stays lost, so the rule above it stands; but a
  chat in that state is not stuck: it tells the person, and the person
  has the pull request closed, by its own chat if that can still reach
  GitHub or by the landing session.
- **CI's logs cannot be read from here; a failed job's annotations can.** See
  "What done means". A job that fails with nothing but "exit code 2" is a job
  that does not end with the annotations step.

**Measuring, and writing it down**

- **A listed WPT failure is not always the engine's.** Before changing a
  binding to make one listed subtest pass, run the whole suite with the change.
  `domparsing/innerhtml-05.xhtml` (`test-checks-parent-global`) looks like a
  one-line fix that makes it throw in the caller's realm, and it costs 240
  passing subtests of `dom/nodes/Document-createElement.html`, which names the
  frame's `DOMException` as the one a failing `createElement` on the frame's
  document must throw. The engine keeps the receiver's realm — the rule both
  files can nearly hold, and what browsers do — so the row is listed as the
  test's. `docs/findings/68-the-realm-of-a-domexception.md` has the numbers.
- **Run the whole of test262 for a change to the language, not the
  directories that look related.** For Phase 63 the 25 directories about
  iteration said eight more pass and none fewer. The whole suite found four
  fewer, in the directories on classes and async generators: other code had
  been leaning on what was fixed.
  `python3 tools/conformance/run_test262.py --binary before=MAIN --binary now=build/litebird built-ins language annexB`,
  about twelve minutes. CI does not run it, so nothing else will say. #77
  and #79 changed the language and did not run it: five tests of
  `Array.prototype.forEach` stopped passing with the first and ten about
  `eval` with the second, beside the 96 and the 69 that began to pass, and
  nobody knew for a day. Both were found by running it on `main` before and
  after the merge, which anyone can do for a pull request that is already
  merged.
- **Measure what a change costs against `main`'s binary before calling it
  done**, with a second copy of `main`'s binary beside it to see how far a
  binary is from itself (3 to 5% here). The first version of Phase 43 was up
  to 39% slower, and nobody had asked. A loop that allocates can get slower the
  longer it runs, because memory is only reclaimed by `gc()` (Known gaps, 4):
  one over a `Map` took 12 microseconds a loop for its first thousand loops
  and 154 for its eighth thousand (the row on iterating a `Map` below says
  why). Keep such loops short and call `gc()` between measures.
- **A number is copied from a log, with the commit it was measured on.**
  Twice a sentence was written from memory with a number no run had printed,
  and one of them reached `main` (the cost paragraph of Phase 43, corrected
  in Phase 63). If the tree changes after the measurement, measure again or
  say which tree it was.
- **When you merge, correct what counts things**: the floors, and the rows
  of the table below that say your pull request holds a file. Not the suite
  count of README.md any more: since 22 November it is the landing
  session's ("Working together", above).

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
| **Pixels are measured since Phase 120** (`docs/phases/120-pixels-nobody-measured.md`, finding 121): `tools/conformance/render_check.py` renders each page in `tests/render/reftests.json` and decodes the PNG with **its own reader** (all five scanline filters, per-chunk CRC) so the engine is not asked to grade its own writer; `make render-conformance`, and a CI job. 10 pages, 30 assertions, exact equality because box edges are not anti-aliased. The harness self-tests first and was shown to fail: a one-column bug in `BitmapRenderer::fill_rect` reddened 9 of 10. Extended by Phase 122 (`docs/phases/122-the-oracle-reaches-layout.md`, finding 127) to **36 pages, 133 assertions** (Phase 134 added six and fixed three; Phase 135 added two and fixed two): flex main axis (`justify-content` `space-between`/`center`/`flex-end`, `flex-direction: column`, `flex-wrap`), grid tracks and `gap`, floats and `clear`, absolute positioning, `overflow` clipping, a data-URI image, `border-radius` (anti-aliased, so the corners are asserted `not-colour`) and `transform` (the ink moves, the layout does not). Each page may carry a `known_failure` string; the run prints `KNOWN` with the reason and does not count it as a pass, and an entry on a page that **passes** prints `FIXED` and exits 1, so the corpus shrinks rather than accumulating excuses. Phase 193 adds three inline-image reftests, with 47/48 passing and one known failure: `white-space: nowrap` still allows inline replaced elements to wrap. Chromium 153 agrees with all 11 new assertions. Phase 211 (`docs/phases/211-table-and-inline-pixel-oracle.md`, finding 215) adds 15 CSS 2.1 reftests (65 assertions) for table-cell backgrounds/layers/spacing/spans (6 pass, 3 `known_failure`: `tbody` and `<col>` backgrounds unrendered, shorter sibling cell does not stretch to row height) and inline formatting (`text-align`, `line-height`, `inline-block`, `vertical-align`, `white-space: pre`, inline `<span>` horizontal margin/padding: 2 pass, 4 `known_failure`), bringing `tests/render/reftests.json` to **55/63 passing, 8 known** (104 pages / 386 assertions across both corpora). Phase 238 (`docs/phases/238-css-tables-and-inline-formatting.md`, finding 242) fixes `tbody`/`thead`/`tfoot` row-group box sizing, `rowspan >= 1` table cell height stretching, `white-space: nowrap` & `pre`/`pre-wrap`/`pre-line` parsing/wrapping, `vertical-align: top`/`bottom`/`text-top`/`text-bottom`, `display: inline-block` horizontal IFC flow & atomic painting, and inline horizontal `margin`/`padding`/`border` cursor advance, clearing 6 `known_failure` reftests (`inline_nowrap_keeps_replaced_elements_on_one_line`, `table_layers_cell_over_row_over_tbody_over_table`, `table_cell_background_fills_row_height_of_taller_sibling`, `inline_block_boxes_flow_horizontally_and_wrap`, `inline_vertical_align_top_and_bottom_on_replaced_elements`, `inline_span_horizontal_margin_and_padding_offset_child`) and bringing `tests/render/reftests.json` to **62/66 passing, 4 known** and `tests/render/body-origin.json` to **36/41 passing, 5 known** (clearing `inline_body_honors_its_default_horizontal_margin`, 107 pages / 395 assertions across both corpora). **Phase 264** (`docs/phases/264-css-table-columns-pre-visibility-opacity-and-gradients.md`, finding 268) adds `<colgroup>`/`<col>` display/layout/layering, `white-space: pre`/`pre-wrap`/`pre-line` newline preservation in `LayoutTree.cpp`, `visibility` paint enforcement, multi-layer inline ancestor backgrounds, isolated opacity compositing groups, and `background-image: linear-gradient(...)` with root propagation blocking — clearing all 6 remaining CSS/layout/paint `known_failure` entries across both corpora (`table_colgroup_col_background_shows_through_transparent_cells`, `inline_white_space_pre_breaks_on_source_newlines`, `hidden_body_children_do_not_paint_but_canvas_does`, `inline_body_under_a_translucent_inline_child`, `root_opacity_applies_to_the_document_paint`, `root_background_image_blocks_body_propagation`) and bringing `tests/render/reftests.json` to **64/66 passing, 2 known** (only AVIF picture decode and WebGL) and `tests/render/body-origin.json` to **40/41 passing, 1 known** (only empty-block/sibling margin collapse). **Phase 275** (`docs/phases/275-webgl-software-pipeline.md`, finding 279) lands a software WebGL 1.0/2.0 rendering pipeline and GLSL ES 1.00/3.00 compiler backed by the shared canvas pixel buffer, clearing `webgl_clear_paints_canvas_green` and bringing `tests/render/reftests.json` to **65/66 passing, 1 known** (only AVIF picture decode). **Phase 376** (`docs/phases/376-general-vertical-margin-collapse.md`, finding 376) implements general CSS 2.1 §8.3.1 vertical margin collapse in `LayoutBox::layout_block()`, clearing `an_empty_first_block_collapses_with_the_following_margin` and bringing `tests/render/body-origin.json` to **41/41 passing, 0 known**. Paint order left the list in Phase 135, which is the ledger working: the float and `transform` pages had carried reasons since Phase 122 and passed the moment the display list started emitting in Appendix E order. Still open: text-glyph line breaking / bidi inline runs; collapsed table borders remain incompletely measured — Phase 498 adds a passing CSS 2.1 §17.6.2.1 reftest for a wider shared cell border, while equal-width/style and border-origin precedence remain unmeasured; SVG and canvas visual comparisons are incompletely measured; **no WPT reftests are vendored** (`find tests/wpt -name '*-ref*'` is 0); glyph *shape* is not compared, only ink position; Phase 207 (finding 211) adds `make diff-render` to compare full RGBA screenshots between two builds for either corpus or a single page, without making a conformance claim | `tools/conformance/render_check.py`, `tests/render/`, `Makefile`, `.github/workflows/ci.yml` | `docs/phases/120-pixels-nobody-measured.md`, `docs/findings/121-a-pixel-was-never-compared.md` | Adding a reftest is one entry in `tests/render/reftests.json` and needs no engine change, so this row is a good one to extend rather than a claim to take |
| | | | |
| **Paint order is Appendix E since Phase 135** (`docs/phases/135-paint-order-is-appendix-e.md`, finding 140): the row above was added by Phase 122 because `DisplayList::build_recursive` painted in document order, so a float came out under the background of the block after it and a transformed element under a later sibling's ink. `src/render/PaintCommand.cpp` now walks the seven steps of CSS 2.1 Appendix E — own chrome and ink, negative `z-index` stacking contexts, in-flow block backgrounds, floats, inline content, then the box's own stacking contexts ascending by `z-index` — with one function per step (`paint_atom`, `paint_block_backgrounds`, `paint_floats`, `paint_inline_contents`, `paint_stacking_contexts`). **Still open:** a box that clips or establishes a stacking context is painted as one atom, because a flat display list cannot interleave two phases across a clip push/pop, so phases are honoured inside such a box and not across it (finding 140 §4); `inline-block`/`inline-table` internal phases are not separated from their parent's; negative `z-index` is hoisted to the nearest atom rather than the nearest stacking context; `overflow: auto` still scrolls the viewport. The engine's own suite found the one regression (`canvas2d_and_html_paint_arabic_cursive_and_contextual_glyphs` counted two identical `DrawText` commands), and the pixel oracle printed `FIXED` against the float page the moment it started passing | `src/render/PaintCommand.cpp`, `tests/render/reftests.json` | `docs/phases/135-paint-order-is-appendix-e.md`, `docs/findings/140-the-display-list-had-no-phases.md` | Done. The four remaining `known_failure` pages are the cross-axis row and the rounded clip |
| | | | |
| **HTTP authentication is whole except for the parts that need a prompt or a proxy.** Phase 113 read the challenges (RFC 7617 `Basic`, RFC 7616 `Digest`) and Phase 115 (`docs/phases/115-the-rest-of-http-authentications-challenge.md`, finding 120) finished the challenge side: `SHA-512-256` (FIPS 180-4 §6.7, a different function from SHA-512 truncated), `auth-int` over the request body (§3.4.3), `userhash` (§3.4.4, the username field is `H(username ":" realm)` with the algorithm in use), `Authentication-Info`/`nextnonce` (§3.5, with `nc` counted per nonce), `407`/`Proxy-Authenticate` reported as `proxy_auth_schemes`/`proxy_auth_realm`, and a refused credential is **deleted** on a non-stale 401 after an authorized attempt. Phase 162 / finding 167 honors a same-realm Digest `stale=true` challenge: the replacement nonce is retried once without discarding the credential; a repeated stale response is bounded and preserves it. Two bugs in what Phase 113 had already shipped were fixed: `-sess` folded A1 with MD5 whatever the algorithm was (`SHA-256-sess` answered `1dfbe580…` where it should be `1eba72f3…`), and the loader ranked `SHA-512-256` as if it were `SHA-256` by prefix match. Phase 184 ([`docs/phases/184-a-digest-credential-is-digested-in-nfc.md`](docs/phases/184-a-digest-credential-is-digested-in-nfc.md), finding 188) normalizes the username and password to NFC before they are digested, which RFC 7616 §3.4.1 requires and this client had not done: one credential typed precomposed and typed with a combining accent computed two different responses (`2248d1d2…` and `f2c94816…`), and now computes one. `auth_nfc` runs inside `auth_digest_build`, so A1, `userhash` and the `username` field all see the same bytes, and RFC 7616 §3.9.1's published example still answers `8ca523f5…`. ~~no proxy support (`Proxy-Authorization` is never sent, so a 407 is reported and the load fails)~~ **Fixed in Phase 434** ([`docs/phases/434-proxy-authorization.md`](docs/phases/434-proxy-authorization.md), [finding 434](docs/findings/434-the-proxy-was-only-ever-asked.md)): the challenge was parsed and *reported* (`proxy_auth_schemes`/`proxy_auth_realm`) and that was all — the comment above `auth_note_proxy_challenge` said "this client does not send to proxies". There is now a **second store** (`g_proxy_auth_store`, `set_proxy_credentials`/`has_proxy_credentials`/`clear_proxy_credentials`/`proxy_credential_count`), a second authorizer `auth_proxy_authorization_for` that ranks challenges as the origin's does but reads only that store and keys nonce bookkeeping by the proxy authority, and one bounded retry in `load_http` that sends `Proxy-Authorization` and forgets the pair on a non-stale `407` (a stale Digest nonce keeps it). **The separation is the point, not a detail**: RFC 9110 §11.7 keeps the two protection spaces apart, and the existing suite already asserted a document credential must not be sent to a proxy (`tests/test_suite.cpp`, the `407` block) — reusing `set_auth_credentials` would have turned a missing feature into a credential leak, so `tests/suites/434-proxy-authorization.cpp` asserts both directions in one test. ~~no general `http://` proxying, and a `Digest` proxy challenge is not separately measured~~ **Proxy routing and Digest `407` completed in Phase 492** ([`docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`](docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md), [finding 492](docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md)): `ResourceLoader` honors `HTTP_PROXY`/`HTTPS_PROXY`/`ALL_PROXY`/`NO_PROXY` (`http://` absolute-form requests, `https://` HTTP/1.0+1.1 `CONNECT` tunnel before TLS with caller `Proxy-Authorization` stripped inside TLS, fail-closed invalid proxies), isolates proxy Digest nonces under a `\x01proxy:` key prefix with exact wire method and request-target, supports `stale=true`, `Proxy-Authentication-Info` `nextnonce`, and `:80` host aliases, suppresses `Set-Cookie` on `407`, handles CORS `OPTIONS` preflights and redirect hops without forwarding `Proxy-Authorization`, and exposes `resolve_proxy_connect_407` / `note_proxy_connect_success` shared with `WebSocket` (`tests/suites/492-http-websocket-proxy-routing.cpp`, `tools/security/verify_https.py` 33/33, `make test` 533/533; js-conformance 1153/1158, dom- 678/678, xml- 1718/1718). **Still open:** no prompt (credentials come from `set_auth_credentials`/`set_proxy_credentials`), no TLS directly to an `https://` proxy, and the store holds UTF-8 octets with any `charset` other than `UTF-8` refused; `Basic` is not normalized, because RFC 7617 asks for none | `src/net/ResourceLoader.cpp` (`g_proxy_auth_store`, `auth_proxy_authorization_for`, `http_proxy_for`, `resolve_proxy_connect_407`, `retry_http_407_if_authorized`), `include/litebird/net/ResourceLoader.hpp`, `tests/suites/434-proxy-authorization.cpp`, `tests/suites/492-http-websocket-proxy-routing.cpp`, `tools/security/verify_https.py`, `tests/test_suite.cpp` | `docs/phases/113-http-authentication-challenges.md`, `docs/phases/115-the-rest-of-http-authentications-challenge.md`, `docs/phases/162-digest-stale-retries.md`, `docs/phases/434-proxy-authorization.md`, `docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`, `docs/findings/117-a-401-was-just-a-failed-load.md`, `docs/findings/120-a-published-vector-can-be-wrong.md`, `docs/findings/167-stale-digest-nonce-is-not-a-refusal.md`, `docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md` | The digests are held to published vectors and to an independent implementation, and the wire is a loopback server this repository starts. **RFC 7616 §3.9.2 as printed is wrong** — erratum 4897; the suite asserts the corrected pair and says why |
| | | | |
| **`FormData` bodies reach the wire as `multipart/form-data` since Phase 488** ([`docs/phases/488-formdata-bodies-are-multipart.md`](docs/phases/488-formdata-bodies-are-multipart.md), [finding 488](docs/findings/488-formdata-was-a-to-string.md)). Every body path stringified a FormData — `extract_body_init` (`fetch()`, `new Request()`, `fetch(Request)`) in `src/net/Fetch.cpp`, the `Response` constructor there, and `XMLHttpRequest.send()` in `src/js/DomWindowBindings.cpp` — so the wire carried the literal text `[object FormData]` with `text/plain;charset=UTF-8`. One serializer in `src/js/DomFormBindings.cpp` now emits RFC 7578 parts (per-body boundary, `name=` with `%` `"` CR LF percent-encoded, `filename="blob"` for nameless Blobs and empty-named Files, per-part `Content-Type` defaulting to `application/octet-stream`, CRLF endings, closing `--boundary--\r\n`); a script-set `Content-Type` wins in all three places. File bytes come from the shared `blob_bytes`. Verified by `tests/suites/488-formdata-bodies-are-multipart.cpp` (structure, escaping, order, defaults, the explicit-type win, the `Response` path; the suite fails on the old tree with `content-type is multipart: not truthy` and body `"[object FormData]"`) and by `tools/conformance/verify_formdata_body.py`, which POSTs from the CLI to a raw TCP loopback server: `CHECK:fetch=200`, `CHECK:xhr=200`, `PASS` on bytes, parts, `Content-Length`. **Phase 528** ([`docs/phases/528-fetch-and-xhr-honor-http-proxy.md`](docs/phases/528-fetch-and-xhr-honor-http-proxy.md), [finding 528](docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md)) closes the HTTP proxy item with an end-to-end loopback test: both `fetch()` and XHR send POSTs through `HTTP_PROXY` to reserved `.invalid` destinations, and the proxy receives the absolute-form URL and exact body. No engine change was needed; both APIs already use `ResourceLoader::load_for_page()`, which Phase 492 taught to route through proxies. Still open: streaming `ReadableStream` bodies, HTML form *navigation* multipart bodies, and filename transcoding beyond the four escaped characters | `src/net/Fetch.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/DomFormBindings.cpp`, `include/litebird/js/DomBindings.hpp`, `tests/suites/488-formdata-bodies-are-multipart.cpp`, `tests/suites/528-fetch-and-xhr-use-http-proxy.cpp`, `tools/conformance/verify_formdata_body.py` | [`docs/phases/488-formdata-bodies-are-multipart.md`](docs/phases/488-formdata-bodies-are-multipart.md), [`docs/findings/488-formdata-was-a-to-string.md`](docs/findings/488-formdata-was-a-to-string.md), [`docs/phases/528-fetch-and-xhr-honor-http-proxy.md`](docs/phases/528-fetch-and-xhr-honor-http-proxy.md), [`docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md`](docs/findings/528-fetch-and-xhr-proxy-routing-had-no-integration-test.md) | The boundary is random per body (18 OS-random bytes, hex); not derived from content, not baked in. `filename="blob"` matches Chromium/Firefox; the spec's wording was not re-audited for the empty-name File edge |
| | | | |
| **General ES-module semantics and transferable messaging remain open.** Phase 66 gives module workers a MIME-checked static graph subset (default/named/namespace imports; simple declaration/default/named exports; named and namespace re-exports) and gives Worker/Window/same-agent `MessagePort` neutral graph packets for primitives, ordinary objects and arrays — Phase 605 widens the packet to everything `structuredClone` clones (`Map`, `Set`, `RegExp`, `Date`, `Error`, `DOMException`, `ArrayBuffer`, the typed arrays and `DataView`, a view over the one cloned buffer). Named imports and `export *` are live, Phase 575 adds `export * as ns from` as one live namespace binding, and Phase 583 adds per-module `import.meta` with its resolved URL. **Phase 624 links cyclic static graphs before evaluation:** export names (including `export *`) reach a fixed point, modules get stable namespaces and live getters before their bodies run, and depth-first evaluation runs each module once while preserving hoisted functions and lexical TDZ. `module_worker_cycles_link_before_evaluation_and_run_once` covers live imports, star and namespace re-exports through a cycle, function hoisting, TDZ, and per-module evaluation counts. Still unsupported: dynamic `import()`, top-level `await`, module `<script>` support, transferable ownership handoff, transferred/cross-agent ports, and `messageerror`; functions, symbols, DOM/host/exotic values and non-empty transfer lists reject with `DataCloneError` | `src/js/Worker.cpp`, `src/js/JsOps.cpp`, `src/js/DomWindowBindings.cpp`, `src/js/DomBindings.cpp` | Phase 66 / finding 72 (`docs/phases/66-es-module-workers-and-structured-clone.md`, `docs/findings/72-es-module-workers-and-structured-clone.md`) | Phase 66 also makes the process-wide symbol/interface registries process-lifetime allocations, retaining Phase 40’s exit-order safety while removing their static-destructor race | **`export * from './mod.js'` done in Phase 105 / finding 111** (`docs/phases/105-export-star-a-module.md`): the star is recorded in `ModuleTransform::star_exports`, the source module's namespace is republished beneath the module's own names, `default` is not republished and a nearer declaration wins. A namespace property is now an enumerable getter that resolves when it is read, not a copy made when the wrapper finished. Phase 416 ([`docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md`](docs/phases/416-a-modules-exports-were-copies-of-its-bindings.md), finding 416) made the namespace getters live over the *binding* instead of over a snapshot: the wrapper published each export as `Object.defineProperty(exports, name, {get: function(){ return local; }})`, a getter closed over the module's own scope, and now returns its exports instead of leaving them on a global (the global kept every module the worker evaluated alive — 39,201 cells alive against 1,626). `import * as ns` and `export *` therefore answer 1, 2. **Named imports are live since Phase 559** ([`docs/phases/559-live-named-module-imports.md`](docs/phases/559-live-named-module-imports.md), finding 559): the import environment now resolves names through accessors to the dependency's live namespace, preserving strict module execution, immutable imports and `undefined` `this` for a bare imported-function call; the regression changes the old `import { n, bump }` result from 1, 1 to 1, 2. **Phase 575** ([`docs/phases/575-module-namespace-reexports.md`](docs/phases/575-module-namespace-reexports.md), [finding 575](docs/findings/575-module-namespace-reexports-were-refused.md)) adds `export * as ns from`: the transformer represents it as a generated namespace import plus an exported binding, so the dependency namespace (including `default`) remains one object through further named re-exports. `module_namespace_reexports_are_live` checks identity, live values, namespace keys, and immutable imports. **Phase 583** ([`docs/phases/583-module-import-meta.md`](docs/phases/583-module-import-meta.md), [finding 583](docs/findings/583-module-workers-had-no-import-meta.md)) gives each module a stable, null-prototype `import.meta` object with a writable, enumerable, configurable `url` set to the resolved module URL. `module_worker_import_meta_is_per_module_and_stable` checks identity within and across modules, URLs, and descriptors; the core object semantics match Node v22.22.3 without requiring host-specific extra fields. Still open: cycles, dynamic `import()`, top-level `await`, and module `<script>` support; transferable messaging gaps above remain open too || | | | |
| | | | |
| **The exception a `DOMException` is made in is the receiver's realm**: `domparsing/innerhtml-05.xhtml` stays listed as `test-checks-parent-global` because it asks for the caller's realm where `dom/nodes/Document-createElement.html` (240 passing subtests) asks for the frame's. The engine keeps the receiver's, as browsers do; no implementation passes both. `make_dom_exception` asks the node's realm first, then the method's | `src/js/DomBindings.cpp` (`make_dom_exception`), `include/litebird/js/DomBindings.hpp` | [`docs/phases/62-the-realm-of-a-domexception.md`](docs/phases/62-the-realm-of-a-domexception.md); [`docs/findings/68-the-realm-of-a-domexception.md`](docs/findings/68-the-realm-of-a-domexception.md); `tests/wpt/README.md` | Settled by measurement: the candidate change scored 7,759/8,009 with 240 unlisted. Do not re-open without a Chrome, Firefox and Safari run |
| | | | |
| **`TextDecoder` and `TextEncoder` reach script, and the decoder reads in pieces since Phase 163.** Phase 127 (`docs/phases/127-textdecoder-and-textencoder-reach-script.md`, finding 132) installed the two globals over the tables Phase 47 and Phase 110 had already built: all 40 decoders by their 228 labels, `decode()` taking an `ArrayBuffer` or any view, `fatal`/`ignoreBOM`, BOM stripping, `encode()` answering a real `Uint8Array`, and `encodeInto()` writing into one. Phase 163 ([`docs/phases/163-textdecoder-in-pieces.md`](docs/phases/163-textdecoder-in-pieces.md), finding 168) added `{stream: true}`: the bytes a chunk ends inside of are held back and put in front of the next chunk, the BOM is sniffed once per stream (a second one is data, a split one is waited for), a fatal stream that ends inside a character throws on the flush, and ISO-2022-JP's mode — chosen by an escape sequence — crosses the chunk through `decode_stream_chunk`. Phase 194 ([`docs/phases/194-the-byte-order-mark-belongs-to-a-utf-decoder.md`](docs/phases/194-the-byte-order-mark-belongs-to-a-utf-decoder.md), finding 198) took the BOM back out of the byte layer, where it had been a prefix check run for every encoding: §7.1 skips the first *scalar value* when it is U+FEFF, and only a UTF-8 or UTF-16 decoder can produce one, so `FE FF` is U+FFFE to a UTF-16LE decoder and `windows-1252`'s `EF BB BF` is `ï»¿`. `strip_byte_order_mark` now runs on the decoded string and `do_not_flush`/`restart_decoder` are §7.2's flag and first step, so a one-shot call sniffs its BOM again, a fatal error resets the decoder, and ISO-2022-JP's escape mode no longer outlives the call it was set in. What is held back is decided by scanning the chunk *forward*, one character at a time: a backwards walk over trailing bytes is wrong for EUC-KR and Big5, where a trailing byte can be a lead. Phase 209 (`docs/phases/209-the-cut-that-was-two-cuts.md`, finding 213) found the streaming oracle itself failing: `pending_tail` decided how many bytes to hold back by scanning from ASCII on every call, discarding the escape-chosen mode that `decode_iso2022_jp` had correctly carried, so a chunk cut between a double-byte pair's lead and trail byte after an earlier cut had left the decoder in the double-byte mode assembled the pair from the wrong two bytes — 596 of 2450 partitions of 19 byte strings differed from the one-shot answer, now 0, and the suite walks every partition (it fails with `got 596, expected 0` on the unfixed decoder). **Classic-worker coverage** came in Phase 206 ([`docs/phases/206-the-codecs-inside-a-worker-scope.md`](docs/phases/206-the-codecs-inside-a-worker-scope.md), finding 210): both globals were already in a worker's scope, because the install runs from `JsInterpreter`'s setup and a worker builds its own interpreter, and `text_codecs_are_installed_in_a_worker_scope` now runs nineteen probes inside a classic worker and answers them with `postMessage` — guarding the install with `if (m_document)` makes every one of the nineteen differ, which no suite did before. **Phase 276 (finding 280) took the first of the open items away, because it was not true:** the row said `TextDecoder` had no `stream` option -- so did the header of `src/js/TextCodec.cpp` -- and it has had one since Phase 163, with the partial bytes held in `DecoderState::stream_bytes`: a three-byte character split across two chunks answers `""` then `"€"`, a truncated tail flushes to `U+FFFD`, and `fatal` holds mid-stream and throws only at the flush, all four identical to Node v22.22.3. `make verify-text-codec` (`tools/conformance/verify_text_codec.py`, new) now runs 27 cases of both codecs against Node and requires the same answers, so this cannot drift into prose again. It found one real defect on its first run: `new TextDecoder().decode.length` answered **1** where the Encoding Standard's table and Node both say **0** (the argument is optional), now fixed. **Still open:** `TextEncoder` gains nothing from a `stream` option (`encode()` answers UTF-8 only, where a lone surrogate is always `U+FFFD`, and Node has none either); the `<meta charset>` prescan is still one pass over the first 1,024 bytes; `TextDecoderStream`/`TextEncoderStream` exist in neither scope and need `ReadableStream`/`WritableStream`/`TransformStream`, none of which this engine has, so they are a Streams phase and not a codec one. **Phase 463** ([`docs/phases/463-codecs-in-module-and-nested-workers.md`](docs/phases/463-codecs-in-module-and-nested-workers.md), finding 463) closes the remaining realm-coverage gap: a module worker and its nested classic child each perform a UTF-8 `TextEncoder`/`TextDecoder` round trip and send the result through `postMessage` to the page. No engine source change was needed; each worker receives the codecs from its own interpreter setup. | `src/js/TextCodec.cpp`, `src/net/TextEncoding.cpp`, `include/litebird/net/TextEncoding.hpp` | `docs/phases/110-the-other-way-through-the-encoding-tables.md`, `docs/findings/116-a-decoder-is-not-an-encoder.md`, `docs/phases/127-textdecoder-and-textencoder-reach-script.md`, `docs/phases/163-textdecoder-in-pieces.md`, `docs/findings/168-a-decoder-could-not-be-fed.md`, `docs/phases/194-the-byte-order-mark-belongs-to-a-utf-decoder.md`, `docs/findings/198-the-bom-was-a-byte-prefix.md`, `docs/phases/206-the-codecs-inside-a-worker-scope.md`, `docs/findings/210-the-worker-case-was-unasserted.md`, ARCHITECTURE.md Phase 47, section 5; AUDIT.md, finding 53 | The encoder is done and the interface is done. The stream's oracle is the engine's own whole decode — every **partition** of a byte string must answer what one call answers, and one cut is not every partition: the defect Phase 209 fixed needed two cuts, in a particular order, and was invisible to all of the single ones — because Node's ICU tables differ from the standard for some Big5 and gb18030 pointers, so another engine is not a reference for *those*, only for the BOM, error-mode and cut-invariance rules. |
| | | | |
| **Big5's single bytes are errors, and the sweep that said otherwise was wrong since Phase 245** ([`docs/phases/245-the-sweep-read-three-decoders-as-one.md`](docs/phases/245-the-sweep-read-three-decoders-as-one.md), [finding 249](docs/findings/249-big5-0x80-is-an-error-and-the-sweep-was-wrong.md)): a byte sweep over `0x80..0xFF` using Node's `TextDecoder` as the reference reported that `decode_big5` wrongly maps `0x80` and `0xFF` to U+FFFD, and a `0x80 -> U+0080` branch was written to match. It was checked against `whatwg/encoding`'s `encoding.bs` and is false: Big5's decoder has **three** steps where the sweep assumed four — ASCII is itself, `0x81..0xFE` is a lead byte, and **everything else returns error**. 0x80 is neither, so U+FFFD is the standard's answer and the engine was right all along. The clause the sweep expected lives in the **neighbouring** decoders: Shift_JIS step 4 says "ASCII byte **or 0x80**", gb18030 step 5 says "If byte is 0x80, then return U+20AC (€)" — **both already correct in this engine**, which is exactly why a sweep across the three manufactures a defect in the one that is right. Two more witnesses agree: the vendored corpus is silent (`big5_errors.html` has eight byte sequences and **no 0x80 at all**, so `make wpt` cannot move and its not moving proves nothing), and the Big5 **encoder** refuses U+0080 (encoder step 2 gives a byte only for an ASCII code point, and U+0080 has no index entry) — a decoder answering it would emit a character this engine cannot write. **No engine change:** `src/net/TextEncoding.cpp` is untouched and the drafted branch was reverted. **The sweep exists since Phase 283** (`docs/phases/283-the-encoding-sweep-the-row-asked-for.md`, [finding 288](docs/findings/288-icu-is-wrong-about-three-tables.md)): `tools/conformance/verify_encoding_tables.py` compiles a harness against the two objects that hold the tables and drives every one of them back through `decode_with_encoding` — 27 single-byte tables **both directions**, all 23,940 `kIndexEucKr` pointers, all 19,782 `kIndexBig5` (including the four two-code-point entries), all 11,280 `kIndexJis0208` via Shift_JIS (including 1,880 private-use), and three samples of each of the 207 `kIndexGb18030Ranges` with step 6's gap clause. **46,315 positions, 0 mismatches**, so the answer to "whether some other decoder disagrees with its own index" is no for every decoder this engine has. A **Node cross-check** compares the same tables against ICU and counts three encodings separately because ICU is the one that is wrong: `koi8-u` pointers 46/62 (table U+045E/U+040E, Node U+255D/U+256C), `windows-1253` byte 0xAA (no pointer, Node accepts it), and **`windows-1255` byte 0xCA** (table U+05BA in the unbroken run U+05B9/U+05BA/U+05BB, Node U+FFFD) — the third found by this tool. Two things that were learned by trying to break it and are now in the tool's docstring: a **0 entry in an index means "no pointer"**, not U+0000 (reading it as a code point produced 150 false mismatches, the same error class as the sweep this row is about), and **an internally consistent corruption is invisible to a check that only reads this engine** — injecting `0x1234` into `kSingleByte` was reported as 0 mismatches by every decoder check *and* by an encoder/table consistency probe, and only the Node cross-check saw it. **Still open:** the table row that asked for Big5 0x80 to be U+0080 describes correct behaviour and should be struck. **[Phase 375](docs/phases/375-encoding-tables-held-to-the-standard.md) ([finding 375](docs/findings/375-the-tables-were-only-checked-against-themselves.md)) closed the other half:** `tools/conformance/verify_encoding_index.py` (`make verify-encoding-index`, in CI) fetches `whatwg/encoding`'s own index files at a pinned digest and compares all 91,441 positions — the 27 single-byte tables, every multi-byte index including the 1,192 Big5 pointers the file leaves out, and the 207 gb18030 ranges — so a table generated from a bad revision is now caught against the standard rather than against the decoder that reads it. **0 mismatches**, and red on three injected defects, one per kind of table. What it does not do: it reads the index files, not the standard's test suite, and it says nothing about the shift_jis encoder, ISO-2022-JP's state machine or the `<meta charset>` prescan. | `tests/suites/245-big5-single-bytes.cpp`; Phase 283 adds `tools/conformance/verify_encoding_tables.py` (no `src/` change) | [`docs/phases/245-the-sweep-read-three-decoders-as-one.md`](docs/phases/245-the-sweep-read-three-decoders-as-one.md), [finding 249](docs/findings/249-big5-0x80-is-an-error-and-the-sweep-was-wrong.md), [Phase 283](docs/phases/283-the-encoding-sweep-the-row-asked-for.md), [finding 288](docs/findings/288-icu-is-wrong-about-three-tables.md), [finding 249](docs/findings/249-big5-0x80-is-an-error-and-the-sweep-was-wrong.md); WHATWG Encoding §11.1.1 (Big5), §12.3.1 (Shift_JIS), §10.2 (gb18030) | The suite fails in **three** wrong directions, which is what a guard for this mistake needs: the task's own fix (`0x80 -> U+0080`), ICU's answer for 0xFF (`0xFF -> U+F8F8`), and a "unified" dispatcher passing 0x80 through — the first two fail the same assertion, so a check that only covers one is satisfied by the other being absent. **When a corpus has no case for a byte, a green run is silence, not agreement** |
| | | | |
| **Array destructuring reads the places since Phase 137** ([`docs/phases/137-a-pattern-reads-the-place-not-the-vector.md`](docs/phases/137-a-pattern-reads-the-place-not-the-vector.md), finding 142): `var [x] = a` took the elements of an array whose iterator is the installed one straight from `array_elements`, so a hole was `undefined` to it whatever the index read as — with an accessor on index 0 whose getter returns `"g"`, `var [x] = a` bound `undefined` where `for (x of a)` and `[...a]` gave `"g"` since Phase 108; with `Array.prototype[1] = "p"`, `var [x, y] = [1, , 3]` bound `undefined` to `y` where the language binds `"p"`. `IterationCursor::pull` now reads each place with `js_array_get`, which is what `a[i]` reads: an element costs what it did, and a hole asks `js_array_holes_read_undefined` before looking an index up by name (ten-place patterns 200 → 197 ms over 200,000 iterations on a dense array, 190 → 201 ms where every place is a hole). String and protocol sources were already right, and a replaced `Symbol.iterator` is still asked | `src/js/JsEval.cpp` (`IterationCursor::pull`, the `Mode::Array` case) | [`docs/phases/108-an-accessor-on-an-array-index.md`](docs/phases/108-an-accessor-on-an-array-index.md), section 4, which left it open; the suite is `array_destructuring_reads_the_place_not_the_vector` | Done: 13 checks, 9 of them failing on `main` at `e1414f6`; 308/308 unit suites, and no corpus moved — js-conformance 1143/1158, DOM 678/678, trees 1973/1973, URL 1188/1188, WPT 9567/9824 |
| | | | |
| **A global declaration is a property of the global object, and now has a descriptor, since Phase 199** ([`docs/phases/199-a-global-declaration-has-a-descriptor.md`](docs/phases/199-a-global-declaration-has-a-descriptor.md), finding 203): §9.1.1.4 makes the global declarations non-configurable data properties of the global object, but this engine keeps them in the global environment and lets the object reach them through `lookup_fallback`. `has_own_property` asks the hook; `descriptor_for` did not, so **39 names** were simultaneously an own property and not one — every constructor, the error family, `eval`/`parseInt`/`parseFloat`/`isNaN`/`isFinite`, `JSON`, `Math`, `Reflect`, `Promise`, the collections, `ArrayBuffer`, `DataView`, `Date`, `RegExp`, the typed arrays, `globalThis`, `undefined`, `NaN`, `Infinity` and the URI functions all answered `Object.getOwnPropertyDescriptor(this, name) === undefined` while `hasOwnProperty` said `true`. That is the exact pair `propertyHelper.js` tests first, which is why 35 test262 cases failed with *Cannot read properties of undefined (reading 'enumerable')* — a message naming neither the property nor the defect. The descriptor is now derived from the binding: a library global is `writable`, non-enumerable, configurable; a script's `var` or function declaration is writable, **enumerable**, non-configurable; `undefined`/`NaN`/`Infinity` are writable-false **and** configurable-false (§9.1.1.4's one non-configurable kind); and `let`/`const`/`class` stay *not* properties of the global object, which `is_lexical` decides. test262 14,969 → **14,980** of 15,686, 0 lost; js-conformance 1,145 → **1,146**; dom-conformance 678/678. `__proto__` **landed in Phase 371** (finding 371): it was in no property table at all — `get_property` synthesised the name and `set_property` mirrored it — so the descriptor, `hasOwnProperty`, `in` and `getOwnPropertyNames` all said it did not exist while `({}).__proto__` and `o.__proto__ = p` worked. It is now a real `{get, set}` accessor on `Object.prototype` (enumerable: false, configurable: true), and **both fast paths stand aside** under three conditions: no own `__proto__` entry on the receiver, `Object.prototype`'s accessor still the installed one, and the receiver's chain reaching `Object.prototype` at all — the third is what makes `o.__proto__ = null; o.__proto__` answer `undefined` and not `null`, as Node does. `is_hidden_key` also exempts this one name: `__proto__` matches its `__name__` pattern, so it was filtered out of `own_keys` even once installed. +13 test262 (15,143 → **15,156** of 15,686), +4 js-conformance (1,146 → **1,150**), dom-conformance 678/678, 0 lost; the 3 cases still failing in the directory need `Proxy`. ~~**Still open in this family:** the 190 remaining `defineProperty`/`defineProperties` cases are **undiagnosed**~~ **Partly diagnosed and fixed in Phase 388** ([`docs/phases/388-array-set-length.md`](docs/phases/388-array-set-length.md), [finding 388](docs/findings/388-the-descriptor-path-had-two-lengths.md)) — the family is **not** closed, but it is no longer undiagnosed. Two causes were in `define_own_property`'s `length` handling: (1) the descriptor path never ran §10.4.2.4 step 4, so `Object.defineProperty(arr, 'length', v)` was a different operation from `arr.length = v` — it did not delete the places above the new length and did not refuse when one was non-configurable; the sweep now runs, above the plain-attributes shortcut, because that shortcut returns early for exactly the `{ value: n }` shape every one of these tests uses; (2) making `length` non-writable wrote `Enumerable|Configurable` instead of `Writable`, and `configurable: true` on it was accepted where §10.4.2.3 step 3.a.i refuses it. test262 15,153 → **15,168 (+15, 0 broken)**, `defineProperties` 580 → 586 of 632 and `defineProperty` 1,074 → 1,080 of 1,131, `language` unmoved, `make test` 450/450, `js-conformance` and `wpt` unchanged. **Fixed in Phase 553** ([phase](docs/phases/553-define-properties-converts-before-defining.md), [finding](docs/findings/553-object-define-properties-mutated-before-a-later-conversion-error.md)): §20.1.2.3.1's descriptor-conversion pass was interleaved with property definition, so a later descriptor getter could observe an earlier target mutation or throw after it. The code now records every descriptor before applying any; the suite is red on the old tree and Node v22.22.3 agrees that a conversion error leaves the target unchanged ([suite](tests/suites/553-define-properties-converts-before-defining.cpp)). Test262 `built-ins/Object/defineProperties` remains **592/632**, with 0 gains and 0 losses; those failures are separate cases. **What remains, by message, is still measured:** ~25 cases want a `TypeError` in other shapes this sweep does not reach (a descriptor combining `value` with an attribute change and the remaining `defineProperties` application/refusal cases), ~14 are *\"0 descriptor should not be enumerable\"* — the dense representation still has no attribute bits for a plain index, which is the original claim and is true for that path — 5 are the `\"a === 10\", actually 0` family, and 3 are `BigInt64Array` being undefined. Start the next phase from those messages, not from \"190 undiagnosed\" | `src/js/BuiltinsObject.cpp` (`descriptor_for`, `install_object_builtins`), `include/litebird/js/JsInterpreter.hpp` (`Binding::is_lexical`), `src/js/DomWindowBindings.cpp` (the Window exotic that claims the name), `src/js/JsValue.cpp` (`get_property`, `set_property`, `is_hidden_key`), `tests/suites/553-define-properties-converts-before-defining.cpp` | Phase 199 / finding 203, Phase 371 / finding 371, Phase 553 / finding 553 (`docs/phases/553-define-properties-converts-before-defining.md`, `docs/findings/553-object-define-properties-mutated-before-a-later-conversion-error.md`); `built-ins/Object/getOwnPropertyDescriptor/*`, `built-ins/Object/prototype/__proto__/*`, `built-ins/*/prop-desc.js`, `tools/conformance/run_test262.py`; suites `global_declarations_have_descriptors`, `proto_is_a_property_of_object_prototype`, `object_define_properties_converts_every_descriptor_before_defining` | Two answers to "is this an own property" live in this engine — the property map and the `lookup_fallback` hook — so a third place that asks must be checked for both. **Put a new block before the exotic lookup, not after it**: the Window exotic answers `has()` true for every global name and then describes none of them, so anything appended to the end of `descriptor_for` is silently swallowed (the first version of this fix changed nothing for that reason). A `let` in the global scope must never get a descriptor, or it becomes a property the standard says it is not |
| | | | |
| ~~**A data property on an index of an array has no attributes of its own.**~~ **Fixed in Phase 249** ([`docs/phases/249-array-writes-that-must-refuse.md`](docs/phases/249-array-writes-that-must-refuse.md), [finding 253](docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md)). `Object.defineProperty(a, "0", { writable: false })` now keeps all three attributes: the element's value and flags are captured before the place is made a hole, the map entry holds them, `has_accessors` makes the map visible to reads and to `hasOwnProperty`, and `Object.getOwnPropertyDescriptor` answers `writable: false`. `length` is the same story — the count stays the value, the map holds the attributes, a `{ writable: false }` definition makes `a.length = 0` and `push` throw, and a `length` value that is negative, fractional or above 2^32−1 is the ArraySetLength `RangeError`. The same phase gave the seven result-building array methods `CreateDataPropertyOrThrow` (§7.3.6) instead of `[[Set]]`, so a species result with a non-writable-but-configurable place is replaced and one with a non-configurable place is a TypeError. **All four `set-length-array-*` cases in `push`/`unshift` pass since Phase 265** ([`docs/phases/265-a-write-to-an-array-index-asks-the-chain.md`](docs/phases/265-a-write-to-an-array-index-asks-the-chain.md), finding 269), which made the element write ask the prototype chain; Phase 265 also found that a definition on an index past the end kept its value in the element and its attributes in the map | `src/js/BuiltinsObject.cpp` (`define_from_descriptor`, `descriptor_for`), `src/js/JsValue.cpp` (the `length` read), `src/js/BuiltinsArray.cpp` (`create_data_property_or_throw`, `fill_species_result`, `copy_places_into`, `dense_path`, `push`, `unshift`) | [`docs/phases/249-array-writes-that-must-refuse.md`](docs/phases/249-array-writes-that-must-refuse.md), [`docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md`](docs/findings/253-an-attribute-defined-on-an-array-was-forgotten.md), Phase 108, Phase 123, Phase 116 §4 | Eight descriptor probes match Node field for field; `built-ins/Array` 2750 → 2767 with 17 fixed and 0 broken, all sixteen `target-array-with-non-writable-property`/`-non-extensible` cases among them; `make test` 393/393. A splice writes its *receiver* with Set and only its returned array with CreateDataProperty — a blanket rewrite broke two cases and had to be reverted |
| | | | |
| **The refused `delete` and its message are done since Phase 123** (`docs/phases/123-a-strict-delete-refuses.md`, finding 128): a property that is not configurable — and an array's `length`, which `[[Delete]]` used to answer `true` for — answers `false` in sloppy code and is a `TypeError` in strict code with V8's words; `delete name` is answered (a `var` `false`, a configurable global property removed, an unresolvable name `true`, `this` `true`) and is the language's early `SyntaxError` in strict code. **One consequence stays open:** an index of an array defined through a descriptor keeps no attributes, so deleting one does not throw (the row above) — the array half of this row was closed by Phase 249 and Phase 265. ~~`arguments`' prototype is `Array.prototype`, so its message says `#<Array>`~~ **Fixed in Phase 289** ([`docs/phases/289-arguments-is-an-object.md`](docs/phases/289-arguments-is-an-object.md), [finding 360](docs/findings/294-an-arguments-object-was-an-array.md)): an arguments object is an ordinary object with `%Object.prototype%` and its own `@@iterator` — the same function object as `%Array.prototype.values%` (§10.4.4.7) — so `[...arguments]` and `for…of` keep working. Moving the prototype alone broke 75 test262 cases; the standard had a second half. ~~**Still open there:** `callee` (§10.4.4.6) is `undefined` and not own, and mapped arguments (§10.4.4.2) are not modelled~~ **Both done in Phase 372** ([`docs/phases/372-arguments-is-an-object.md`](docs/phases/372-arguments-is-an-object.md), [finding 372](docs/findings/372-arguments-was-a-copy.md)): a sloppy function's `arguments` is a **mapped** arguments exotic object — one binding per simple parameter, resolved by name in the call's environment, so `arguments[0] = 42` reaches `a` and `a = 99` reaches `arguments[0]`, while a strict function's stay separate — and `callee` is an own non-enumerable `Writable\|Configurable` property holding the function, which strict code still does not have. Two things worth keeping: the `base[number]` fast path in `eval_arguments` answered the element **without** calling `get_property`, so an exotic was never consulted on a read (it now requires `!base.object_val->exotic`); and **Node does not follow §10.6 step 5.b.i** — `{value: 5}` writes the value into the parameter and *keeps* the mapping, where the spec's SameValue rule unmaps it. Only `{writable: false}` and an accessor descriptor unmap. Same-tree test262 15,147 → 15,149, 0 lost; `make test` 442 | `src/js/JsEval.cpp` (`case JsTokenType::Delete`) | [`docs/phases/108-an-accessor-on-an-array-index.md`](docs/phases/108-an-accessor-on-an-array-index.md), section 4, where it was met | Found while checking `pop` of an accessor that is not configurable, which does throw. Whether the code is strict is known where the operator is evaluated |
| | | | |
| **An array method no longer copies its receiver, since Phase 129** ([`docs/phases/129-an-array-method-must-not-copy-its-receiver.md`](docs/phases/129-an-array-method-must-not-copy-its-receiver.md), finding 134): `receiver()` used to read index 0 up to `length` before the method looked at an argument, so `{ 0: 9, length: Infinity }` was `std::bad_alloc` or SIGKILL and `{ length: 2**32 }` was an allocation where the standard wants a `RangeError`. test262 `built-ins/Array/prototype` went 1,391 → 1,523 of 1,632, 22 crashes → 0, 132 gained and none lost. **The length is no longer a count of storage (Phase 288).** The row asked for an audit of the methods that *move* elements; thirteen probes of them against Node found no disagreement in what they *answer*, and the audit's unasked-for case found the defect underneath them all: `a.length = 1e8` allocated 88 bytes per named-but-empty place, so it was OOM-killed, and `a.length = 4294967295` — a legal length — threw `std::bad_alloc` into script. A length may now be held in the array's own entry with the elements covering no more than it. Three defects went with it: the invented `2^26` cap on `new Array`, a `RangeError` invented at 2^24 for a stray index write, and `JSON`/spread/descriptor/`getOwnPropertyNames` all reading the element count as the length. `a.length = 1e7` is 507 ms → 0 ms, `make test` **419**, test262 **15135 → 15139 pass, 0 lost** ([`docs/phases/288-a-length-cannot-be-counted.md`](docs/phases/288-a-length-cannot-be-counted.md), finding 293). **`reduce` and `reduceRight` walk the places as they reach them since Phase 213** ([`docs/phases/213-reduce-asks-for-each-place.md`](docs/phases/213-reduce-asks-for-each-place.md), finding 217, [`docs/findings/217-reduce-listed-the-places-before-it-walked.md`](docs/findings/217-reduce-listed-the-places-before-it-walked.md)): `reduce` uses `walk_present_indices` and `reduceRight` walks `k` down asking `HasProperty` at each step (`built-ins/Array` 2,726 → 2,745 / 3,083, +19 / -0). **Array built-ins conformance landed in Phase 595** ([`docs/phases/595-array-builtin-conformance.md`](docs/phases/595-array-builtin-conformance.md), [finding 595](docs/findings/595-array-builtin-conformance.md)): installed `Symbol.isConcatSpreadable` and rewrote `concat` to construct the species result first, check `2^53 - 1`, and handle spreadable non-arrays/sparse arrays; removed duplicate `copyWithin` and `find` registrations; replaced `receiver()` with `this_object()` (`ToObject(this)`) and captured `%Object.prototype.toString%` for `Array.prototype.toString`; fixed `create_data_property_or_throw` non-configurable property/accessor refusal and omitted forced `length` on `flat`/`flatMap` species targets; fixed `walk_present_indices` above `kMaxDenseGap`, `join` length-before-separator and empty-separator holes, and `includes`/`indexOf` `length == 0` early exit and sparse `includes`. `built-ins/Array` **2,858 → 2,930 / 3,083 (95.0%, +72 gained, 0 lost, 2 → 0 timeouts)**; `built-ins/Array/prototype` **2,691 / 2,812 (95.7%)**; `built-ins/Symbol/isConcatSpreadable` **1 / 2**; `make test` **628 / 628** + 114 cross-origin checks. **Still open:** of the 153 remaining failures in `built-ins/Array`, 133 require `BigInt`/`Proxy`/`$262`, 2 hit the `find`/`findLast` 16-million `kMaxWalkedIndices` bound (waiting on VM speed, as above: an empty 20M loop costs 3.65 s against Node's 13 ms), and 18 sit outside `BuiltinsArray.cpp` (`MappedArguments`, `isConstructor(parseInt)`, `Array.fromAsync` microtask scheduling, `JsValue.cpp` sparse `length` truncation, bound-function constructability); `pop`/`shift`/`splice` at a length near 2^32-1 are slow for that same VM reason; and the methods that *move* elements — `reverse`, `sort`, `splice`, `fill`, `copyWithin`, `shift`, `unshift`, `with`, `toSpliced` — and the iterator objects were not audited for *cost* (only for answers) and some still loop to `length_of` | `src/js/BuiltinsArray.cpp`, `include/litebird/js/JsBuiltins.hpp` (`kSymbolIsConcatSpreadableKey`), `tests/suites/595-array-builtin-conformance.cpp` | [`docs/phases/129-an-array-method-must-not-copy-its-receiver.md`](docs/phases/129-an-array-method-must-not-copy-its-receiver.md), [`docs/findings/134-an-array-method-copied-what-it-could-not-hold.md`](docs/findings/134-an-array-method-copied-what-it-could-not-hold.md), [`docs/phases/595-array-builtin-conformance.md`](docs/phases/595-array-builtin-conformance.md), [`docs/findings/595-array-builtin-conformance.md`](docs/findings/595-array-builtin-conformance.md) | Adding a method is one `walk_present_indices` call; the crashes were all in the one `receiver()` helper |
| | | | |
| **`structuredClone` keeps the type of what it copies since Phase 252** ([`docs/phases/252-structured-clone-keeps-its-types.md`](docs/phases/252-structured-clone-keeps-its-types.md), finding 256): it was a walk over own enumerable properties, so a `Map` came back `{}` without `size` or `get`, and a `Set`, a `RegExp`, a typed array and an `ArrayBuffer` likewise; a transfer list was not read at all. It now switches on the type as HTML §2.7.6 does — `Map`/`Set` entries in order, `RegExp` pattern and canonical flags with `lastIndex` 0, bytes and geometry for `ArrayBuffer`/typed array/`DataView`, a transfer list that detaches the source — and the `seen` map keeps the graph's shape, so a view and its buffer clone to one buffer. Functions, host objects, Promises and the weak collections are a `DataCloneError`; a `Symbol` is a `TypeError`. **Phase 605 ([`docs/phases/605-message-packets-carry-the-clone-set.md`](docs/phases/605-message-packets-carry-the-clone-set.md), [finding 605](docs/findings/605-the-packet-was-the-smaller-clone.md)) closed the message-path clause:** the neutral packet `js_write_structured_clone` builds — the one `Worker`, `MessagePort` and window `postMessage` send — carries the same set now (the keyed collections, `RegExp` with `lastIndex` 0, `Date`, the error fold of §2.7.4 step 18 with a non-enumerable own `message` and an own `cause`, `DOMException`, `ArrayBuffer`, and typed arrays and `DataView` over the one cloned buffer), every expected value Node v22.22.3's. **Still open:** a `Symbol` is a `DataCloneError` in Node (this engine cannot carry one at all), the message wording is the engine's, and a non-empty transfer list on the message path still refuses — ownership handoff is the separate job | `src/js/BuiltinsObject.cpp` (`structured_clone`, the transfer list), `src/js/BuiltinsCollections.cpp`, `src/js/BuiltinsRegExp.cpp`, `src/js/TypedArray.cpp`, `tests/suites/252-structured-clone-keeps-its-types.cpp` | `docs/phases/252-structured-clone-keeps-its-types.md`, `docs/findings/256-structured-clone-flattened-every-type.md` | Node v22.22.3 is the oracle for every case in the suite; the packet's transfer list is the remaining separate job |
| | | | |
| **`AggregateError` exists since Phase 285** ([`docs/phases/285-an-error-that-collects.md`](docs/phases/285-an-error-that-collects.md), finding 290): it was the one error type of §20.5.7's eight that the library did not install, so `typeof AggregateError` was `undefined` and test262's `built-ins/AggregateError` was 0 of 25. `Promise.any` had been pretending: on total rejection it made a plain `Error`, hid `name: "AggregateError"` on it and hung `errors` off it, so the value was neither an `AggregateError` nor an instance of one, and its `errors` was a slot per input — `[undefined]` for an empty list, a hole for every input that never rejected. The constructor is now installed beside the other seven (its prototype made on first use, rooted, because the realm's own constructor belongs to another file), message defined only when one was given, and `Promise.any` counts what rejected so an `undefined` reason is kept apart from one that has not settled. **Still open:** the four tests left need `Proxy`, `$262`, or a deletable global (next row) | `src/js/BuiltinsObject.cpp` (`install_error_builtins`), `src/js/Promise.cpp` (`promise_any`), `include/litebird/js/JsOps.hpp` | `docs/phases/285-an-error-that-collects.md`, `docs/findings/290-aggregate-error-did-not-exist.md` | Node v22.22.3 is the oracle; test262 `built-ins/AggregateError` 0/25 → 21/25 |
| | | | |
| **A built-in global is an own property of the global object since Phase 404** ([`docs/phases/404-the-global-object-could-not-list-what-it-could-find.md`](docs/phases/404-the-global-object-could-not-list-what-it-could-find.md), finding 404). **Was:** `'Error' in globalThis` is `true` and `Object.prototype.hasOwnProperty.call(globalThis, 'Error')` is `true`, and `Object.getOwnPropertyDescriptor(globalThis, 'Error')` answers `{writable: true, enumerable: false, configurable: true}`, which is right — but `Object.getOwnPropertyNames(globalThis)` lists only `requestAnimationFrame`, `cancelAnimationFrame`, `queueMicrotask` and `crypto` (Node lists all 128), and `delete globalThis.Error` answers `true` and leaves `Error` in place. `JsIntrinsics::add_global` keeps the library's globals in a vector beside the property map, and the two are not kept in step, so every completeness or enumeration question about the global object — `test262`'s `prop-desc` checks among them — answers for the four that happen to be there. Measured on `cb0b4b2`, found by Phase 285 (finding 290), which is why one of its four remaining test262 cases fails. **Fixed:** `lookup_fallback` and `assign_hook` each take a name the caller already has, so nothing could ask *which* names the object owns — `Object.getOwnPropertyNames(globalThis)` reported **5** (only the names that were property-table entries) against Node's 129, and `delete globalThis.Error` answered `true` while erasing nothing. Two hooks (`JsObject::own_keys_hook`, `own_property_hook`) let `own_keys`, `[[Delete]]` and `has_own_property` ask, and `Binding::is_builtin` — set once by `mark_all_builtin()` when the environment holds only what the engine declared — keeps the lists apart: a built-in is in `getOwnPropertyNames` and **not** in `Object.keys`, a script's `var` is in both, a `let` in neither. 5 → **78** names; test262 15,177 → **15,179**, js-conformance 1,152/1,158 and dom-conformance 678/678 unchanged, 461 engine suites, 0 lost. **Still open:** the `%`-slot half of this row (a script reading `el['%classList']`), which is a different mechanism | `src/js/JsOps.cpp` (`JsIntrinsics::add_global`, `find_global`, the global object's enumeration), `src/js/BuiltinsObject.cpp` | `tests/suites/285-aggregate-error.cpp` (the probe), `docs/phases/285-an-error-that-collects.md` §4 | No write-up yet; the four globals that are own properties show what the shape should be |
| | | | |
| **A definition names the function it makes, and a spread of a method definition's `name` was `[object Object]`.** Phase 159 (`docs/phases/159-a-definition-names-the-function-it-makes.md`, finding 164) gave §15.4.4/§15.4.5 SetFunctionName its three forms: a symbol key contributes `[` + its description + `]` (and nothing when there is none), an accessor contributes `get `/`set `, and a grouped assignment target (`(f) = function () {}`) is *not* a named evaluation while the initialiser of a pattern/parameter is. **Still open in this family:** an anonymous callable in a *default export* — `export default function () {}` is named `default` by §16.2.3.6, and modules are not parsed here; ~~and `Symbol.prototype.description` on an undescribed symbol (`Symbol()` answers `""` here, the language `undefined` — one line in `BuiltinsObject.cpp`, and test262's `Symbol/prototype/description/*` is the oracle)~~ **Done in Phase 399** ([`docs/phases/399-symbol-description.md`](docs/phases/399-symbol-description.md), [finding 399](docs/findings/399-the-description-was-an-own-property.md)). It was **not** one line: the description was stored in the symbol's *property table*, which made it an own property (`hasOwnProperty(Symbol('x'), 'description')` was `true`, and `getOwnPropertyNames` listed it — test262's `is-not-own-property.js` asks exactly this), and a table of `std::string` had no way to spell "no description" distinct from `Symbol("")`. It rides in the value's `Extra` block now — `symbol_description` and a `symbol_has_no_description` flag, set only for `Symbol()` and `Symbol(undefined)` — with `symbol_description_text()` as the one place printing and property-key hints read it. My first attempt put the flag in the property table under its own key, which made `hasOwnProperty(Symbol(), '@@noDescription')` true: an observable key added to fix an observable key, caught by a probe written for it. test262 15,168 → **15,177 (+9, 0 broken)**, `built-ins/Symbol` 65 → 66 of 98 (seven description cases, including `is-not-own-property`), `language` unmoved, `make test` 454/454. Still open in `built-ins/Symbol`: `this-val-non-symbol.js` needs `Proxy`, which this engine has not | `src/js/JsEval.cpp` (`defined_name`, `name_function`), `src/js/JsParser.cpp` (`explicitly_grouped`), `src/js/BuiltinsObject.cpp` (the symbol description getter) | Phase 159 / finding 164; `language/expressions/object/fn-name-*`, `language/statements/class/definition/fn-name-*` | `defined_name` is the one place the rule lives now; a new definition site calls `name_function` rather than passing a hint to `make_function`, because the parser pre-names every method and a hint only reaches a function with no name. Check the two `evaluate_named` callers in `JsEval.cpp` (`eval_assign` and the default-value paths) before touching it: the assignment half is gated on `explicitly_grouped`, and the parameter/pattern half deliberately is not |
| | | | |
| ~~**The rest of the native functions the standard gives no `[[Construct]]` are still treated as constructors**~~ **Done in Phase 621** ([phase](docs/phases/621-ecma-globals-that-are-not-constructors-refuse-new.md), [finding](docs/findings/621-a-typeerror-is-not-always-the-refusal.md)): the seven ECMA globals — `eval`, `decodeURI`, `decodeURIComponent`, `encodeURI`, `encodeURIComponent`, `escape`, `unescape` — carry the Phase 599 payload mark now, and `js_construct`'s built-in path makes the ordinary base, so a native called through `new` whose body answers a primitive answers the object (§10.2.3.4 step 12; `new clearTimeout()` is `{}` here as in Node). The audit's timer globals and `structuredClone` were the audit's own misread: the `TypeError` Node answers `new setTimeout()` with is the body's argument validation, not the construct refusal — the function's own `prototype` exists and jsdom constructs its timers too, so the engine had agreed with both oracles all along. Red at `621-ecma-globals-that-are-not-constructors-refuse-new.cpp:69` on the old tree. test262 15390 unchanged; js- 1153/1158, dom- 678/678, WPT 9570/9824 unchanged; `make test` **647 suites** | `src/js/BuiltinsString.cpp`, `src/js/JsInterpreter.cpp`, `src/js/JsOps.cpp`, `tests/suites/621-ecma-globals-that-are-not-constructors-refuse-new.cpp` | [Phase 599](docs/phases/599-non-constructor-native-functions.md), finding 599; [Phase 621](docs/phases/621-ecma-globals-that-are-not-constructors-refuse-new.md), [finding 621](docs/findings/621-a-typeerror-is-not-always-the-refusal.md) | Measured, not assumed — and the discriminator matters: a body that validates its arguments throws for every caller, so the bare fact of a `TypeError` under `new` names neither the refusal nor the defect. The own `prototype` property or the message's wording does. |
| | | | |
| **`MappedArguments` retains its enclosing `JsEnvironment` via a strong `shared_ptr` (`m_env`), leaking sloppy direct-`eval` scopes** (found in Phase 586): `JsParser.cpp` sets `uses_arguments = true` on any non-method sloppy function containing a syntactic `eval(...)` call; creating `MappedArguments` captures `m_env` via `std::shared_ptr<JsEnvironment>`, forming an uncollectable `JsEnvironment -> arguments JsObject -> MappedArguments -> m_env` cycle (+523 cells per call observed in `tests/test_suite.cpp` `automatic_gc_reclaims_churn_without_calling_gc`). | `src/js/JsEval.cpp` (`MappedArguments`), `src/js/JsParser.cpp` (`uses_arguments`), `src/js/Heap.cpp` | [Phase 586](docs/phases/586-assignment-reference-semantics.md), [finding 586](docs/findings/586-assignment-reference-semantics.md) | `tests/suites/586-assignment-reference-semantics.cpp` wraps direct-`eval` test helpers in concise object methods (`is_method`) so `automatic_gc` stays flat until `MappedArguments` participates in GC tracing or avoids strong `m_env` cycles |
| | | | |
| **What a function is, in small**: ~~nothing tells a built-in that is a constructor from one that is not (`new Math.max()` makes an object)~~ **No longer true — fixed by Phase 158 (finding 163, `docs/phases/158-a-method-is-not-a-constructor.md`).** `js_define_method` now makes every built-in method (and `Math.max`'s own installer, which builds its values first) with `js_make_method`, so a method has no `[[Construct]]`: the 51 test262 `not-a-constructor` cases that ask `isConstructor(f)` passed, and `new Object.keys([])` is a `TypeError`. Both of the examples that named a *method* went with it: `class X extends Math.max {}` and `Reflect.construct(F, [], Date.now)` now throw the language's `TypeError`. Phase 284 adds non-constructible `Math.f16round` with direct binary16 rounding (263,955 Node/Python comparisons and test262 0/5 → 5/5; [phase](docs/phases/284-a-number-rounded-to-binary16.md), [finding](docs/findings/289-no-binary16-rounding-in-math.md)); `Float16Array` and DataView float16 methods remain separate. Phase 369 adds `Math.sumPrecise` with exact accumulation and one rounding (10,013 Python/Node numeric comparisons and 8 iterator comparisons; test262 0/10 → 9/10, the remaining case needs BigInt syntax; [phase](docs/phases/369-an-exact-sum-rounded-once.md), [finding](docs/findings/369-a-sum-that-rounded-every-step.md)). Phase 523 derives the shortest `toExponential` exponent from the same decimal as its significand (3,110/3,412 → 3,412/3,412 Node cases; [phase](docs/phases/523-exponential-shortest.md), [finding](docs/findings/523-exponential-shortest.md)). Phase 500 compensates the scaled `Math.hypot` sum to retain many small terms (249/279 → 279/279 Decimal/Node cases within two ulps; [phase](docs/phases/500-math-hypot-accuracy.md), [finding](docs/findings/500-math-hypot-accuracy.md)). Phase 478 rounds `parseInt` power-of-two radix integers once (1,320/1,506 → 1,506/1,506 Python/Node cases; [phase](docs/phases/478-parse-int-power-radices.md), [finding](docs/findings/478-parse-int-power-radices.md)); other radices were not audited. Phase 465 rounds exact decimal ties in `toExponential` and `toPrecision` to the larger magnitude (4,418/4,428 → 4,428/4,428 Node cases; [phase](docs/phases/465-number-significant-rounding.md), [finding](docs/findings/465-number-significant-rounding.md)). Phase 444 fixes three missing Unicode leading spaces in `parseInt` and `parseFloat` (400/444 → 444/444 Node cases; [phase](docs/phases/444-parse-numeric-whitespace.md), [finding](docs/findings/444-parse-numeric-whitespace.md)). Phase 429 preserves the sign when a negative nonzero value rounds to zero in `toFixed`, while actual negative zero stays unsigned (115/144 → 144/144 Node cases; [phase](docs/phases/429-to-fixed-zero-sign.md), [finding](docs/findings/429-to-fixed-zero-sign.md)). Phase 407 makes `Number` exponential and precision formatting return non-finite receivers after argument conversion but before the range check (104/138 → 138/138 Node comparisons; [phase](docs/phases/407-number-format-special.md), [finding](docs/findings/407-number-format-special.md)). Phase 392 prevents `Math.cbrt` overflow on finite extremes (4,112/4,115 → 4,115/4,115 Decimal/Node probes; [phase](docs/phases/392-math-cbrt-extremes.md), [finding](docs/findings/392-math-cbrt-extremes.md)). Phase 383 sequences `Math.atan2` and `Math.pow` argument conversions left-to-right (22/22 Node probes, 8/22 before; [phase](docs/phases/383-math-converts-left-before-right.md), [finding](docs/findings/383-math-converted-the-second-argument-first.md)); other built-ins are not broadly audited. **Not open any more (Phase 208): a bound function reached only as a prototype keeps its target.** `Object.create(f.bind(target))` went on calling `f` with the wrong `this` after a collection: the collector counts a payload's captures and bound target, so a payload one handle holds is no root, and `Heap::mark_value` marked the payload's cell and closure but not the two vectors' contents, so the target was freed under a live function. `prototypes.dat`'s "reachable only as a prototype" case (recorded from Node.js) had answered `undefined` since it was written and now answers `bound kept`: js-conformance **1,146 → 1,147 / 1,158**, `prototypes.dat` 70/76 → 71/76, `make test` 355/355. Still open in this row: ~~`class X extends f.bind(null) {}` is accepted where the language refuses it — a bound function is a constructor but has no `prototype` to extend~~ **Fixed in Phase 403** ([`docs/phases/403-a-bound-function-has-no-prototype-to-extend.md`](docs/phases/403-a-bound-function-has-no-prototype-to-extend.md), [finding 403](docs/findings/403-the-extends-clause-ignored-a-missing-prototype.md)): the class evaluation read the parent's `prototype` and had two outcomes where §15.7.14 step 5 has three — the missing `else` is a `TypeError`, so a parent whose `prototype` is neither an object nor `null` (a bound function has no such property at all) is refused. The check sits after `IsConstructor`, as the spec's order has it, so a parent that is not a constructor keeps its own message. `language/statements/class/subclass/superclass-bound-function.js` passes; test262 +3 with 0 broken, `make test` 461/461, js-conformance 1,153/1,158; ~~`Object.getOwnPropertyNames(f)` lacks `length` and `name`, and `f.name = 'x'` takes effect~~ **also no longer true — Phase 146 (`docs/phases/146-a-functions-name-and-length-are-its-own.md`) made both own non-writable properties**; async and generator functions have `Function.prototype` itself as their prototype, where the language has an object for each kind between the two (three test262 tests, `AsyncFunctionPrototype-is-not-callable.js` and its relatives, passed while `Function.prototype` was not callable and fail since Phase 34); a property of a prototype that cannot be written does not stop an assignment to the object that inherits it | `src/js/JsOps.cpp`, `src/js/JsValue.cpp`, `src/js/BuiltinsObject.cpp` (`bind`), `include/litebird/js/Heap.hpp` (`JsObject::not_constructor` is the bit to set) | ARCHITECTURE.md, Phase 34, section 9; four failing cases of `prototypes.dat` | Phase 114 made `instanceof` ask `Symbol.hasInstance` and made a script function with no object `prototype` throw the language's `TypeError`, which is what `x instanceof` a bound function could not be asked before (a bound function delegates to its target now). Four host constructors still have no `prototype` (`Worker`, `WebSocket`, `IntersectionObserver`, `ResizeObserver`; `Headers`, `Response`, and `Request` gained per-realm `.prototype` objects in Phase 173, finding 177): a *native* function with no `prototype` is left answering `false`, so `1 instanceof Math.max` is `false` too. Give those four a `prototype` and the operator can throw for every function that has none |
| | | | |
| **A `JSON.parse` reviver is told the text it read, since Phase 405** ([`docs/phases/405-the-reviver-was-never-told-what-it-read.md`](docs/phases/405-the-reviver-was-never-told-what-it-read.md), [finding 405](docs/findings/405-the-text-was-there-and-the-reviver-could-not-see-it.md)): §25.5.1/§25.5.5 give a reviver a third argument, a context Record `{source}` holding the text the value was written as, and this engine called it with two. That is the half that makes Phase 393's `JSON.rawJSON` useful — a number too large for a `double` parses to `Infinity`, and only the original text can write it back out: `JSON.stringify(JSON.parse('{"a":1e1000}', function (k, v, c) { return typeof v === "number" ? JSON.rawJSON(c.source) : v; }))` is `{"a":1e1000}`, where before `c` was `undefined`. **The asymmetry is the trap:** §25.5.1 makes the Record only for a value that is not an Object, so a nested object and array get `{}` with no `source` while a nested primitive gets one — and the root gets the whole text trimmed, so `JSON.parse(' 1 ')` gives `"1"`. The source is a `std::map` keyed by the **holder and the key** the value was put under, because a primitive has no identity to key on; the parser records each span as it goes and `internalize` looks the pair up. Red on three engines — no third argument (fails `arguments.length` is 2), `source` on every value including containers (fails `'source' in c` for `[]`'s element), and an untrimmed root (fails `" 1 "`); two of the first three assertions written for it were themselves wrong and Node corrected them (`[1]`'s element 0 *does* have a source; the root is visited, so `[true,false]` yields three entries). **Resolved in Phase 541 (finding 541):** a duplicate key's span is the **last** one written — the reviver is visited once per property with the last writer's value, so its context says what *that* value was written as, which is what Node v22.22.3 answers in every shape (`{"a":1,"a":22}` gives value 22 with source "22"); Phase 471's suite had asserted first-wins while citing the same Node, and its duplicate-key expectations were rewritten from fresh probes. And the spans are now recorded only when a reviver will read them — §25.5.5's own step order (ToString, then IsCallable, then the parse) asks the question before the parse — which measured 4,570 → about 1,900 ms for ten parses of a 2.1 MB, 200,000-primitive document, with a reviver parse unchanged. The remaining clause is history: `Array.fromAsync`/`Promise.try` landed in Phases 412 and 490. **Extended in Phase 555 (finding 555):** test262 built-ins/JSON runs 140 of 166 — the 10 failures that were engine defects (Number/String wrapper conversion with the hint the call gives, the replacer list's ToString of wrapper items, the space argument's slot dispatch and float truncation, the reviver walk's CreateDataProperty write-back, and a forward-replaced value losing its parse source) are fixed; the 26 that remain need Proxy (19), BigInt literals (6) or $262 (1). **Phase 600 (finding 600)** fixes a further source-matching edge: `internalize` uses SameValue instead of strict equality so changing a later `-0` to `+0` (or vice versa) invalidates its source. A 62-check suite includes object/array holders, unchanged signs, underflow, getters and duplicate-key spelling; Node v26.13.1 agrees, and test262 stays 140/166. See [`docs/phases/600-json-reviver-same-value.md`](docs/phases/600-json-reviver-same-value.md) and [`docs/findings/600-json-reviver-source-used-strict-equality.md`](docs/findings/600-json-reviver-source-used-strict-equality.md). **Phase 607 (finding 607)** fixes source ancestry for moved parsed containers: a descendant may use its source-table entry only while every ancestor matches its own eligible parse record. Reusing a parsed object through a replacement branch no longer recovers its old descendant sources; original locations and unrelated siblings retain theirs. The 42-check suite passes in Node v22.22.3; the saved base fails 40. See [`docs/phases/607-json-reviver-source-ancestry.md`](docs/phases/607-json-reviver-source-ancestry.md), [`docs/findings/607-json-reviver-sources-followed-moved-objects.md`](docs/findings/607-json-reviver-sources-followed-moved-objects.md). **Phase 610 (finding 610)** fixes array traversal: capture length once and visit every integer index below it, including holes and non-enumerable elements, without visiting extra named properties. Keys are streamed instead of preallocated; arguments remain on the object path. The 29-check suite agrees with Node v22.22.3; the saved base fails 16 and JSON test262 stays 140/166. See [`docs/phases/610-json-reviver-array-indices.md`](docs/phases/610-json-reviver-array-indices.md), [`docs/findings/610-json-reviver-arrays-used-own-keys.md`](docs/findings/610-json-reviver-arrays-used-own-keys.md). **Phase 617 (finding 617)** fixes reviver write-back: use CreateDataProperty, not Set, resetting configurable own descriptors and bypassing inherited setters without invoking author reflection hooks. Rejected sealed/frozen/nonextensible/readonly-length definitions are ignored; true abrupt completions propagate. Fifty checks match Node; the saved base fails 34. Array indices share Array methods' existing own-index writer. See [`docs/phases/617-json-reviver-defines-data-properties.md`](docs/phases/617-json-reviver-defines-data-properties.md) and [`docs/findings/617-json-reviver-assignment-was-not-a-definition.md`](docs/findings/617-json-reviver-assignment-was-not-a-definition.md). | `src/js/BuiltinsJson.cpp`, `src/js/BuiltinsObject.cpp`, `src/js/BuiltinsArray.cpp` | [Phase 393](docs/phases/393-a-number-the-double-could-not-hold.md), [finding 393](docs/findings/393-the-number-was-a-double-and-the-text-was-lost.md); ECMA-262 §25.5.1, §25.5.3.1, §25.5.5 | **A reviver's `source` is the value's own span, not the document's** — `JSON.parse('  1  ')` gives `"1"`. Key the map by `(holder, key)`, never by value identity: a primitive has none |
| | | | |
| **Array reflection still defines a plain index through Set.** Phase 617 found that `Reflect.defineProperty` on an array hole can invoke an inherited setter and fail to create an own property; the plain-attributes shortcut also accepts configurable:true on a sealed dense index. Growing beyond readonly length throws even with Reflect's false-returning mode. JSON now bypasses this path, but direct Object/Reflect definitions still need one validated own-index implementation. | `src/js/BuiltinsObject.cpp` (`define_parsed_descriptor` array-index shortcut) | Phase 617 / finding 617; [`docs/phases/617-json-reviver-defines-data-properties.md`](docs/phases/617-json-reviver-defines-data-properties.md) | Open. Node yields `true,0,true,99`, `false,1`, `false`; the saved base and fixed engine yield `true,1,false,7`, `true,99`, and TypeError. Preserve partial descriptor defaults and Object-versus-Reflect rejection behavior. |
| | | | |
| **`Date.prototype.toJSON` is generic since Phase 489** ([phase](docs/phases/489-date-tojson-is-generic.md), [finding](docs/findings/489-date-tojson-bypassed-the-receiver.md)): it previously required a Date slot and formatted that slot directly, bypassing overridden `toISOString` and numeric conversion hooks. It now performs ToObject, ToPrimitive with the number hint, returns null only for a non-finite Number, and invokes the receiver's `toISOString` with no arguments, preserving its result and exceptions. | `src/js/BuiltinsDate.cpp`, `tests/suites/489-date-tojson-is-generic.cpp` | ECMA-262 §21.4.4.37; test262 `built-ins/Date/prototype/toJSON` | Closed for this dispatch defect: 39 checks match Node v22.22.3; test262 toJSON 5 → 13/13, Date plus JSON.stringify 587 → 595/677, 8 fixed and 0 lost. Other Date/JSON and shared ToPrimitive-helper gaps remain separate. |
| | | | |
| **Date component conversions are left to right since Phase 493** ([phase](docs/phases/493-date-components-convert-in-order.md), [finding](docs/findings/493-date-components-used-cpp-argument-order.md)): multi-argument `new Date` and `Date.UTC` passed six ToNumber operations as C++ function arguments, whose order is not guaranteed; the GCC build converted month last. The shared helper now sequences all seven conversions before calendar arithmetic. A throw stops immediately; NaN/infinities still allow later conversions. | `src/js/BuiltinsDate.cpp`, `tests/suites/493-date-components-convert-in-order.cpp` | ECMA-262 Date constructor and Date.UTC; Phase 489's remaining Date failures | Closed for this ordering defect: 116 checks match Node v22.22.3; same-base test262 Date 551 → 555/610, exactly four order/error tests fixed and zero lost. Date parsing, invalid-Date setter coercion, timezone handling and realm support are separate. |
| | | | |
| **Invalid Date setters convert arguments before NaN handling since Phase 506** ([phase](docs/phases/506-invalid-date-setters-convert-first.md), [finding](docs/findings/506-invalid-date-skipped-setter-conversion.md)): the shared helper returned before any conversion on invalid non-FullYear receivers, suppressing hooks and exceptions. It now snapshots the time, converts supplied arguments in order, and only then returns NaN without overwriting hook mutations. FullYear recovery uses calendar +0 rather than LocalTime(+0), preserving midnight defaults outside UTC. | `src/js/BuiltinsDate.cpp`, `tests/suites/506-invalid-date-setter-conversion.cpp` | ECMA-262 Date setter algorithms; Phase 493's remaining invalid-Date setter task | Closed for these 14 methods: 222 focused checks pass in UTC, New York and Kolkata; test262 shared-setter directories 171 → 195/195, full Date 555 → 579/610, 24 fixed and zero lost. Node 26.13.1 differs on four FullYear snapshot cases; expectations follow the standard, not those outputs. Parsing, timezone algorithms, missing Symbol.toPrimitive and realms remain separate. |
| | | | |
| **Noncallable Symbol.toPrimitive hooks throw since Phase 519** ([phase](docs/phases/519-noncallable-to-primitive.md), [finding](docs/findings/519-noncallable-to-primitive-fell-back.md)): the shared ToPrimitive helper treated every noncallable exotic hook as absent. It now implements GetMethod's nullish-versus-noncallable distinction immediately after its single lookup, throwing TypeError before ordinary fallback can read valueOf or toString. | `src/js/JsOps.cpp`, `tests/suites/519-noncallable-to-primitive.cpp` | Phase 518's remaining GetMethod gap; test262 isFinite/isNaN noncallable-hook cases | Closed at this dispatch site: 223 focused checks match Node v22.22.3; 157 fail on the baseline. Same-base test262 conversion directories improve 2,596 → 2,600/2,725 and default helper-regression directories 15,236 → 15,240/15,686, eight distinct gains and zero lost. Other GetMethod sites, Symbol-preserving ToPropertyKey and built-in-specific fast paths remain separate. |
| | | | |
| **Object-produced Symbol property keys have broad regression coverage in Phase 538** ([phase](docs/phases/538-symbol-property-key-conversion.md), [finding](docs/findings/538-object-symbol-key-was-stringified.md)): ToPropertyKey previously sent objects through ToString, which rejects a Symbol result. Phase 538 independently implemented the fix, but an equivalent implementation landed concurrently in #544. The main sync retains #544's code; #538's final diff adds only tests/docs, with no production change. | `tests/suites/538-symbol-property-key-conversion.cpp` (helper implementation retained from #544 in `src/js/JsOps.cpp`) | Phase 519's remaining Symbol-preserving ToPropertyKey gap; test262 Object.hasOwn/prototype conversion cases | Closed at the shared helper: 309 checks across eighteen callers match Node v22.22.3; the baseline fails 92. Four additional indexed-access probes cover both interpreter and bytecode VM. Original pre-sync test262 comparison 15,253 → 15,264/15,686: 11 gained and zero lost, not an additional gain over #544. Internal string-backed Symbol keys and missing Symbol.prototype[Symbol.toPrimitive] remain separate. |
| | | | |
| **Symbol wrappers lacked Symbol.prototype[Symbol.toPrimitive] until Phase 570** ([phase](docs/phases/570-symbol-to-primitive.md), [finding](docs/findings/570-symbol-to-primitive-missing.md)): `typeof Object(Symbol())[Symbol.toPrimitive]` was `undefined`; ToPropertyKey therefore used the inherited `toString` and got the display string rather than the wrapped Symbol. Phase 538 had fixed preservation when conversion produces a Symbol but could not manufacture this missing exotic method. | `src/js/BuiltinsObject.cpp` (Symbol prototype installation), `tests/suites/570-symbol-to-primitive.cpp` | Phase 538 wrapper probes; ECMA-262 Symbol.prototype[Symbol.toPrimitive] | Fixed in Phase 570: installs the branded `[Symbol.toPrimitive]` method (length 1, non-writable/non-enumerable/configurable, non-constructor) that returns the wrapped Symbol for primitive or boxed receivers and throws for others, verified by node-matched probes and ToPropertyKey preservation checks. |
| | | | |
| **Date.prototype[Symbol.toPrimitive] exists since Phase 518** ([phase](docs/phases/518-date-symbol-to-primitive.md), [finding](docs/findings/518-date-primitive-method-was-missing.md)): the shared conversion helper's Date-class string-first workaround was not a real, inheritable or borrowable method. The prototype now exposes the generic OrdinaryToPrimitive algorithm with exact hint/receiver validation, lazy method lookup, original receiver, zero call arguments and the specified metadata. The three-line Date-class fallback is removed, so null/undefined opt-out uses ordinary number-first conversion. | `src/js/BuiltinsDate.cpp`, `src/js/JsOps.cpp`, `tests/suites/518-date-symbol-to-primitive.cpp` | ECMA-262 Date.prototype[Symbol.toPrimitive] and OrdinaryToPrimitive; Phase 506's remaining Date gap | Closed for this method: 93 checks match Node v22.22.3; same-base test262 Date 579 → 593/610, 14 fixed and zero lost; method directory 4 → 18/18. Non-nullish noncallable exotic methods in the shared GetMethod path, Date parsing/formatting, Temporal and realms remain separate. |
| | | | |
| **Date parsing rejects the forbidden expanded year -000000 since Phase 551** ([phase](docs/phases/551-date-negative-zero-year.md), [finding](docs/findings/551-date-negative-zero-year-was-accepted.md)): multiplying the parsed integer year by its sign erased the distinction from valid year zero. After recognizing the existing ISO grammar, the parser now returns recognized NaN for a negative sign and zero year, preventing legacy fallback; valid positive zero and nonzero expanded years are unchanged. | `src/js/BuiltinsDate.cpp`, `tests/suites/551-date-negative-zero-year.cpp` | Date parsing gap left by Phases 493/506/518; ECMA-262 Expanded Years; test262 Date parse/constructor year-zero cases | Closed in this ISO path: 111 checks pass in UTC, New York and Kolkata, 63 fail on baseline; Date test262 593 → 595/610, two gained and zero lost. Node v22.22.3 differs on eight date-only legacy-policy cases, documented rather than called a conformance gain. General legacy parsing, other ISO validation, timezone algorithms, formatting and realms remain separate. |
| | | | |
| **Date display years use their own minimum-four-digit format since Phase 561** ([phase](docs/phases/561-date-display-years.md), [finding](docs/findings/561-date-display-used-iso-years.md)): UTC/GMT displays incorrectly reused ISO signed-six-digit years, while local date displays left negative years unpadded. A dedicated display-year helper emits a minus only for negative years and pads the absolute year to at least four digits; the ISO formatter stays unchanged. | `src/js/BuiltinsDate.cpp`, `tests/suites/561-date-display-years.cpp` | Formatting gap left by Phases 518/551; ECMA-262 DateString and Date.prototype.toUTCString | Closed for display-year spelling: 236 checks pass in the plain engine, canonical ASan/UBSan engine and Node across UTC, New York and Kolkata; baseline fails 57/59/55. Date test262 595 → 598/610, three gained and zero lost. Legacy parsing, other ISO validation, timezone algorithms, locale support, realms and Date metadata/alias identity remain separate. |
| | | | |
| **Date's GMT and UTC names denote the same function since Phase 566** ([phase](docs/phases/566-date-gmt-alias.md), [finding](docs/findings/566-date-gmt-was-a-wrapper.md)): two installations of the same callback created distinct function objects and gave GMT the wrong original name. The UTC method is now created once and installed under both property names; shared function mutations are observable, while replacement/deletion of either prototype property remains independent. | `src/js/BuiltinsDate.cpp`, `tests/suites/566-date-gmt-alias.cpp` | Alias-identity gap left by Phase 561; ECMA-262 Annex B Date.prototype.toGMTString | Closed for initial alias identity: 59 checks pass in the plain engine, canonical ASan/UBSan engine and Node in UTC, New York and Kolkata; baseline fails seven per zone. Date plus Annex B Date test262 607 → 608/634, one gained and zero lost; GMT directory 2 → 3/3. Unrelated Date metadata, parsing/ISO validation, timezone algorithms, locale support and realms remain separate. |
| | | | |
| **The legacy Date year setter exists since Phase 576** ([phase](docs/phases/576-date-set-year.md), [finding](docs/findings/576-date-set-year-was-missing.md)): `Date.prototype.setYear` was missing, not an alias for `setFullYear`. The new branded length-one method snapshots/localizes DateValue before year conversion, recovers NaN at calendar +0, maps truncated 0–99 to 1900–1999, preserves the snapshot's other fields, and applies UTC/TimeClip. | `src/js/BuiltinsDate.cpp`, `tests/suites/576-date-set-year.cpp` | Remaining legacy Date method gap after Phases 493/506/566; ECMA-262 Annex B Date.prototype.setYear | Closed for this method: 171 checks pass in the plain and canonical ASan/UBSan engines across UTC, New York and Kolkata; baseline fails 160 per zone. Date plus Annex B Date test262 608 → 622/634, 14 gained and zero lost; setYear 14/14 and Annex B Date 24/24. Node v22.22.3 differs on three snapshot cases, documented rather than weakening expectations. [Phase 580](docs/phases/580-date-timezone-zero.md) ([finding](docs/findings/580-date-offset-zero-was-negative.md)) additionally fixes the getter's negative zero for zero timezone offsets using the specified subtraction: 77 checks pass in plain/canonical ASan/UBSan engines and Node across UTC, London, New York and Kolkata; Date plus Annex B Date 622 → 623/634 in UTC, one gained and zero lost, without changing parsing. General timezone/DST algorithms, historical sub-minute offsets, other parsing/ISO validation, locales, realms and unrelated metadata remain open. |
| | | | |
| **Date numeric timezone offsets are range-checked since Phase 569** ([phase](docs/phases/569-date-offset-ranges.md), [finding](docs/findings/569-date-offset-ranges.md)): otherwise recognized date-time strings no longer accept hours above 23 or minutes above 59 as arithmetic offsets; the recognized invalid result cannot fall through to legacy parsing. The existing colonless extension is checked too. | `src/js/BuiltinsDate.cpp`, `tests/suites/569-date-offset-ranges.cpp`, `tools/conformance/verify_date_offset_ranges.py` | Date parsing validation left open by Phase 561 | Closed for numeric-offset ranges: independent arithmetic and Node **256/784 → 784/784**, pinned Date test262 **598/610 unchanged**; other ISO and legacy parsing remain open. |
| | | | |
| **Date end-of-day checks every fractional digit since Phase 574** ([phase](docs/phases/574-date-end-of-day.md), [finding](docs/findings/574-date-end-of-day.md)): for otherwise recognized 24-hour date-times, nonzero minutes, seconds or any fractional digit return NaN without legacy fallback. Zero end-of-day and ordinary-hour millisecond truncation remain intact; fractions beyond three digits are an implementation extension. | `src/js/BuiltinsDate.cpp`, `tests/suites/574-date-end-of-day.cpp`, `tools/conformance/verify_date_end_of_day.py` | ISO Date parsing left open by Phase 569 | Closed for end-of-day components: arithmetic and Node **1,188/1,728 → 1,728/1,728**, pinned Date test262 **598/610 unchanged**. Other ISO and legacy parsing remain open. |
| | | | |
| **Legacy Date time fields are bounded since Phase 584** ([phase](docs/phases/584-date-legacy-overflow.md), [finding](docs/findings/584-date-legacy-overflow.md)): minute, second and GMT-offset digit accumulation no longer overflows signed integers on long input; oversized values are rejected while leading zeroes remain valid. | `src/js/BuiltinsDate.cpp`, `tests/suites/584-date-legacy-overflow.cpp`, `tools/conformance/verify_date_legacy_overflow.py` | Legacy Date parsing left open by Phase 574 | Closed for these accumulators: policy checks **30/78 → 78/78**, three baseline UBSan overflows eliminated; pinned Date test262 **598/610 unchanged**. Other legacy parsing remains open. |
| | | | |
| **Date month normalization avoids an unsafe cast since Phase 594** ([phase](docs/phases/594-date-month-overflow.md), [finding](docs/findings/594-date-month-overflow.md)): check normalized year before conversion and calculate a bounded modulo instead of subtracting huge rounded products. | `src/js/BuiltinsDate.cpp`, `tests/suites/594-date-month-overflow.cpp`, `tools/conformance/verify_date_month_overflow.py` | Date arithmetic left open by Phase 584 | Closed for the unsafe cast and sampled large-month remainder loss: integer oracle **38/50 → 50/50**, targeted sanitizer passes, Date test262 **599/610 unchanged**. The existing year cutoff and large negative quotient rounding remain open. |
| | | | |
| **A local Date wall clock the zone skips or repeats takes the offset from before the transition since Phase 615** ([phase](docs/phases/615-local-wall-clock-disambiguation.md), [finding](docs/findings/615-the-wall-clock-that-was-on-the-wrong-side.md)): `from_local` guessed the offset by reading the wall clock as an instant and correcting once, a fixed-point search that lands on the *later* instant of a repeated wall clock and the *earlier* one for a clock that never happens — ECMA-262 §21.4.1.9 says the opposite for both and names the two cases (2017-11-05 01:30 is UTC-04, 2017-03-12 02:30 is UTC-05, i.e. 03:30 EDT). Every local entry point reaches it: both constructors, `Date.parse` of an offset-less form, and the six local setters. Now every candidate offset whose instant really shows the wall clock is collected, the earliest wins (the repeated case) and, where none does (the skipped case), the offset in force before the transition. The ordinary path is unchanged and cheap: three `localtime_r` calls unless the wall clock is within a day of a transition. | `src/js/BuiltinsDate.cpp`, `tests/suites/615-local-wall-clock-disambiguation.cpp` | Date local-time conversion since Phase 580; ECMA-262 §21.4.1.9 (`UTC ( t )`) | Closed for disambiguation: the new suite is **20/20** and Node v22.22.3 answers the same 20 checks alike, while the previous engine fails 5 of them; 13,392 wall clocks over 2019–2024 in twelve zones (New York, London, Sydney, Lord Howe, Chatham, Santiago, São Paulo, Casablanca, Dublin, Jerusalem, Havana, Tehran) differ from Node on **0** where the previous engine differed on 4–6 in each zone with a transition; test262 **15,399/15,686 unchanged**, JS conformance **1,153/1,158**, DOM **678/678**, `make test` **647/647** and `114/114`. Still open: the offset comes from the C library, so no IANA data of its own, no historical sub-minute offsets, and formatting still prints the C abbreviation. The row this phase was claimed for — *Date month quotient beyond int64* — measured **empty**: above 2^63 every representable month is a multiple of 2048, its exact quotient is never near a rounding boundary, and 570,000 sampled months found **0** differences, so Phase 603 already covered the whole range where the two paths can disagree. |
| | | | |
| **`Reflect.get` and `Reflect.set` use the receiver they are given, since Phase 414** ([`docs/phases/414-the-receiver-nobody-passed.md`](docs/phases/414-the-receiver-nobody-passed.md), [finding 414](docs/findings/414-the-receiver-was-an-argument-and-a-return-value.md)): §28.1.6/§28.1.13 are `[[Get]]`/`[[Set]]` with a receiver; `Reflect.get` uses `js_get_from_chain`, and `Reflect.set` returns the actual `[[Set]]` result. Phase 414 also found `structuredClone(Symbol())` throwing `TypeError`; its original Phase 252 assertion and an explanatory comment both recorded the wrong answer. **Closed in Phase 462** ([`docs/phases/462-reflect-set-defines-on-receiver.md`](docs/phases/462-reflect-set-defines-on-receiver.md), [finding 462](docs/findings/462-reflect-set-could-not-define-on-receiver.md)): the receiver-aware path resolves the target descriptor through its prototype chain, calls an inherited setter with the receiver, refuses non-writable data, updates an existing writable receiver data property without changing its attributes, or creates a default own data property without invoking an inherited receiver setter. Creation checks the receiver, not target extensibility; omitted and explicitly `undefined` receivers are distinguished, and typed-array indices keep their exotic behavior. The thread-local setter scope is removed. The standalone Phase 462 suite has 20 Node v22.22.3-derived assertions. **Still open:** Proxy is absent; `Symbol.dispose`/`asyncDispose` remain deliberately deferred with `using`, which the engine does not parse. | `src/js/BuiltinsObject.cpp` (`Reflect.get`, `Reflect.set`, descriptor lookup), `src/js/JsValue.cpp` (receiver-aware Set, property creation, sparse array descriptors and accessor calls), `include/litebird/js/JsValue.hpp` | ECMA-262 §28.1.6, §28.1.13, §10.1.9.2; HTML 2.7.4 StructuredSerializeInternal step 6; `tests/suites/414-reflect-receiver.cpp`, `414-clone-symbol.cpp`, `tests/suites/462-reflect-set-defines-on-receiver.cpp` | **The receiver is not the target** — test the target descriptor, receiver own descriptor, and the final data property separately; a successful write must not silently change the target or trigger a receiver prototype setter |
| | | | |
| **A `JSON.parse` reviver is told the text it read, since Phase 405** ([`docs/phases/405-the-reviver-was-never-told-what-it-read.md`](docs/phases/405-the-reviver-was-never-told-what-it-read.md), [finding 405](docs/findings/405-the-text-was-there-and-the-reviver-could-not-see-it.md)): §25.5.1/§25.5.5 give a reviver a third argument, a context Record `{source}` holding the text the value was written as, and this engine called it with two. That is the half that makes Phase 393's `JSON.rawJSON` useful — a number too large for a `double` parses to `Infinity`, and only the original text can write it back out: `JSON.stringify(JSON.parse('{"a":1e1000}', function (k, v, c) { return typeof v === "number" ? JSON.rawJSON(c.source) : v; }))` is `{"a":1e1000}`, where before `c` was `undefined`. **The asymmetry is the trap:** §25.5.1 makes the Record only for a value that is not an Object, so a nested object and array get `{}` with no `source` while a nested primitive gets one — and the root gets the whole text trimmed, so `JSON.parse(' 1 ')` gives `"1"`. The source is a `std::map` keyed by the **holder and the key** the value was put under, because a primitive has no identity to key on; the parser records each span as it goes and `internalize` looks the pair up. Red on three engines — no third argument (fails `arguments.length` is 2), `source` on every value including containers (fails `'source' in c` for `[]`'s element), and an untrimmed root (fails `" 1 "`); two of the first three assertions written for it were themselves wrong and Node corrected them (`[1]`'s element 0 *does* have a source; the root is visited, so `[true,false]` yields three entries). **Still open:** the map is rebuilt per call with a `std::string` per primitive (unmeasured), a duplicate key's span wins by insertion order (unasserted), and ~~`Array.fromAsync`/`Promise.try` are still absent~~ **`Array.fromAsync` is done in Phase 412** ([`docs/phases/412-array-from-async.md`](docs/phases/412-array-from-async.md), [finding 412](docs/findings/412-from-async-was-only-ever-a-promise-away.md)): §23.1.3.1 awaits every value and the mapper's result, prefers `@@asyncIterator` to `@@iterator`, falls back to the array-like path, and rejects rather than throwing — with the one throw step 2 has for a `this` that is not a constructor. A built-in has no frame to park, so the await is the blocking loop `eval_await` runs off the interpreter, written out in `BuiltinsArray.cpp`. Fourteen probes compared line for line with Node v22.22.3, identical; `make test` 465/465. **test262 does not move and that is expected: the pinned commit predates the method, so it has no `Array.fromAsync` cases.** `Promise.try` landed in Phase 490 from ECMA-262 §27.2.4.9 because Node v22.22.3 did not implement it. **Fixed in Phase 441 (finding 441, [`docs/phases/441-array-from-async-closes-its-source.md`](docs/phases/441-array-from-async-closes-its-source.md), [`docs/findings/441-array-from-async-did-not-close-the-iterator.md`](docs/findings/441-array-from-async-did-not-close-the-iterator.md)):** one Iterator Record now caches `next` once before result construction, the sync source uses CreateAsyncFromSyncIterator, and AsyncIteratorClose awaits `return` while preserving the caller's throw (even `throw undefined`). It closes only at the mapper call/result-await, CreateDataPropertyOrThrow, and safe-integer-limit sites; `next`/await/step/`done`/`value` failures do not close. Phase 415's probe treated Node's `closed=1` on rejected `next` as the oracle; that was V8's deviation, and Phase 441 pins the spec's no-close behavior instead. `make test` and the before/after conformance totals are in the phase report. | `src/js/BuiltinsJson.cpp` | [Phase 393](docs/phases/393-a-number-the-double-could-not-hold.md), [finding 393](docs/findings/393-the-number-was-a-double-and-the-text-was-lost.md); ECMA-262 §25.5.1, §25.5.3.1, §25.5.5 | **A reviver's `source` is the value's own span, not the document's** — `JSON.parse('  1  ')` gives `"1"`. Key the map by `(holder, key)`, never by value identity: a primitive has none |
| | | | |
| **The global object's `[[Delete]]` agrees with its own `[[GetOwnProperty]]`, since Phase 431** ([`docs/phases/431-two-answers-from-one-object.md`](docs/phases/431-two-answers-from-one-object.md), [finding 431](docs/findings/431-the-descriptor-and-the-delete-disagreed.md)): §9.1.1.4 makes exactly two things non-configurable — `undefined`/`NaN`/`Infinity` (§18.1.1-§18.1.3) and a `var`/function **a script** declares at the top level — and every library global §17-§26 defines is `{writable: true, enumerable: false, configurable: true}`. This engine had it backwards: it marked every engine-declared binding non-configurable and refused all of them in `[[Delete]]`, while `[[GetOwnProperty]]` derived `configurable` from **`!is_readonly`** — right for `undefined`, wrong for every function, and right by coincidence for one name out of three. So `Object.getOwnPropertyDescriptor(globalThis, "Object").configurable` was `true` and `delete globalThis.Object` was `false`, two answers from one object. `JsEnvironment::is_configurable_binding` is now the one table (`is_permanent` for the three values and for `hoist_var`'s declarations, `is_builtin` for the library, neither for an implicit global), asked by both paths, and a configurable delete calls **`remove_own`** — Node makes the bare name a `ReferenceError` afterwards, so a boolean alone would have traded one disagreement for a worse one. **The lesson, and it is Phase 414's again:** the Phase 404 suite asserted *both* halves of the contradiction twenty lines apart, under a header saying every expectation was measured against Node — which answers `true` to both. One line was measured and the other written from what the engine did, and the header's credibility covered for it. **A test asserting two things that cannot both be true is a red flag in the shape of a green tick.** Red on three engines, each a different assertion: as it was (`:49`), descriptor fixed but `[[Delete]]` still refusing (`:49`), and `true` without removing the binding (`:50`). **Still open:** a sloppy implicit global (`zz = 3`) still reports `configurable: false`, because the name is created at `src/js/JsEval.cpp:2439` through the same `define` a built-in uses — `define_script_global` is written and waiting for that one call site, which the open #421 owns. | `include/litebird/js/JsInterpreter.hpp` (`Binding::is_permanent`, `is_configurable_binding`, `define_script_global`, `hoist_var`), `include/litebird/js/Heap.hpp` (`own_property_hook`), `src/js/JsInterpreter.cpp` (`install_global_object_hooks`), `src/js/BuiltinsObject.cpp` (`descriptor_for`'s global branch) | ECMA-262 §9.1.1.4, §18.1.1-§18.1.3, the Note under §18.1; `tests/suites/431-global-configurable.cpp`, `404-global-object-owns-its-globals.cpp` | **`configurable` is not `writable`.** Answering one attribute from another is how a wrong answer looks measured. Ask the binding, in one function, and make `[[Delete]]` remove what it says it removed |
| | | | |
| **A script can read and write the engine's own slots**: they are properties whose names begin with `%`, hidden from enumeration and from nothing else. **Phase 393 (finding 393) is the counter-example, and it is there on purpose.** `JSON.rawJSON` (§25.5.3.1) needs an internal slot — `JSON.isRawJSON({rawJSON: '1'})` must be `false` and `Object.create({rawJSON: '1'})` too — so the text lives in the cell's `internal` with a flag beside `not_constructor`, not in a property; the `rawJSON` property the object does have is a report of the slot, and `JSON.stringify` asks the slot. That is the pattern this row asks for: **state a script must not be able to forge goes in the cell, not the property table.** The flag is a ninth `bool` in the padding before `klass`, so `JsObject` does not grow; `internal` is a `shared_ptr<void>` and cannot be `dynamic_pointer_cast` (the earlier draft tried, and does not compile), which is why a sibling bool says which built-in filled it. (A private name used to be the same kind of hole and is not any more: since Phase 88 it is an identity in a table of its own, which no string key reaches.) After `el.classList` was read, `el['%classList'] = 5` makes `el.classList` a number; `method['%home']` is the object `super` is looked up from, and assigning to it changes what `super` finds. The other side of it: a property of the script's own whose name begins with `%`, `#` or `@@`, or has the shape `__x__`, is left out of `Object.keys`, `JSON.stringify`, `for…in`, `Object.assign` and spread, so `var m = {}; m['#/route'] = 'home'; JSON.stringify(m)` is `{}` | `src/js/DomBindings.cpp` (`slot`, `set_slot`, `clear_slot`), `src/js/JsEval.cpp` (`%home`, `%fn`, `%new.target`), `src/js/JsValue.cpp` (`is_hidden_key`) | AUDIT.md, finding 41 | Move the slots off the property table (Phase 34 moved one: `JsObject::not_constructor`), so that no name is special; refusing such a key from a script would only trade one fault for the other. Not beside a row that changes `src/js/Dom*Bindings.cpp` |
| | | | |
| **The default constructor of a subclass no longer iterates its arguments** (Phase 160, `docs/findings/165-a-default-constructor-asked-an-iterator-it-never-had.md`). For a class with no constructor the parser writes `constructor(...args) { super(...args); }`, and since Phase 63 a spread asked the array for its iterator, so a script that replaced `Array.prototype[Symbol.iterator]` was called by `new Derived(1, 2)` — once for each default constructor on the way up — where the language hands the arguments on without iterating. `SpreadExpr` now carries a `synthesised` flag, set only where `parse_class` builds the implicit constructor, and `eval_arguments` copies the elements of a marked spread instead of calling `js_iterate`. The flag records where the spread came from rather than what it looks like: a fix keyed on the constructor's shape also silences a `constructor(...args) { super(...args); }` the *script* wrote, which must keep asking, and `tools/conformance/verify_default_constructor.py` fails on exactly that (`FAIL script-written super spread still asks`). Re-measured: `default-constructor-spread-override.js` fails on the previous binary with `Uncaught Error: @iterator invoked` and passes now; test262 two-binary 14856 → 14857 pass, 0 lost; js-conformance 1145/1158 against 1144/1158; `make test` 317/317 | `include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`, `src/js/JsEval.cpp`, `tools/conformance/verify_default_constructor.py` | ARCHITECTURE.md, Phase 63, section 6; one failing case of `iteration.dat`; `docs/findings/165-a-default-constructor-asked-an-iterator-it-never-had.md` | Closed, not open. `src/js/JsEval.cpp` is the file several open rows share — a change here wants a test262 two-binary run, which is what caught nothing regressing |
| | | | |
| **What an iterator still is not**: a symbol is a string in this engine, so a property key cannot be one. `Symbol.iterator` is the key `"@@iterator"`, and `"@@iterator" in []` is `true` where the case of `iteration.dat` asks for `false`; `BuiltinsArray.cpp` registers the array's iterator under `"Symbol.iterator"` as well, for the same reason. Phase 92 gave each kind a prototype between it and `%IteratorPrototype%`, with the kind's one `next` and a `Symbol.toStringTag`, so `Object.getPrototypeOf(it).next` is a function a script can replace and `Object.prototype.toString.call(it)` names the kind; the loop fast paths now ask whether that `next` is still the installed one (`holds_installed_next`) before reading elements directly, and take the long way when it is not. Phase 531 ([phase](docs/phases/531-iterator-constructor-from-and-helpers.md), [finding](docs/findings/531-iterator-prototype-lacked-es2025-helpers-and-constructor.md)) adds the abstract `Iterator` constructor, `Iterator.from`, `%WrapForValidIteratorPrototype%`, `%IteratorHelperPrototype%`, `%IteratorPrototype%` accessors (`constructor`, `@@toStringTag`), and all 11 helpers/consumers (`map`, `filter`, `take`, `drop`, `flatMap`, `toArray`, `forEach`, `some`, `every`, `find`, `reduce`), taking `built-ins/Iterator` from 15/684 to **315/684** (297/412 ES2025 targets; `*IteratorPrototype` 72/73), and fixes `iteration_result()` own data properties in `BuiltinsArray.cpp`. Phase 560 ([phase](docs/phases/560-generator-prototype-and-generator-function.md), [finding](docs/findings/560-generator-prototype-lacked-methods-and-chain.md)) adds GC-rooted `%GeneratorPrototype%` inheriting `%IteratorPrototype%` (`next`, `return`, `throw`, `constructor`, `@@toStringTag`), per-generator-function `.prototype`, spec descriptors and constructor on `GeneratorFunction` / `%GeneratorFunction.prototype%` (with `super()` returning callable `Function` / `GeneratorFunction` subclass functions), and `try..finally` return propagation (`built-ins/GeneratorPrototype` **61/61**, `built-ins/GeneratorFunction` **21/23**, `built-ins/Iterator` **417/684**). Phase 573 ([phase](docs/phases/573-async-generator-prototype-and-queue.md), [finding](docs/findings/573-async-generator-prototype-lacked-chain-and-queue.md)) adds GC-rooted `%AsyncIteratorPrototype%` (`[Symbol.asyncIterator]`) and `%AsyncGeneratorPrototype%` (`next`, `return`, `throw`, `constructor`, `@@toStringTag`), per-async-generator `.prototype`, `AsyncGeneratorFunction` / `AsyncFunction` compilation and descriptors, and the non-blocking ECMA-262 async generator FIFO request queue and suspension/resumption protocol (`built-ins/AsyncGeneratorPrototype` **48/48**, `built-ins/AsyncGeneratorFunction` **21/23**, `built-ins/AsyncFunction` **17/18**, `language/{expressions,statements}/async-generator` **923/924**, `verify_async_generator.py` **7/7**). Phase 564 ([phase](docs/phases/564-iterator-roots-are-not-external.md), [finding](docs/findings/564-the-traced-root-had-an-opaque-twin.md)) stores `js_make_iterator` roots once in collector-visible state and passes that store into opaque steps; discarded iterators now leave flat one-collection residue while live roots survive GC. **Phase 606** ([phase](docs/phases/606-typed-array-iterators.md), [finding](docs/findings/606-typed-array-iterators.md)) gives typed-array iterators the shared `%ArrayIteratorPrototype%`, inherited `next` and iterator helpers; borrowed array iterator methods also use the typed view's internal length and bounds. **Phase 618** ([phase](docs/phases/618-iterator-next-brands.md), [finding](docs/findings/618-iterator-next-brands.md)) gives Map, Set, String, RegExp String and the shared Web IDL iterator `next` distinct internal brands, preserving cross-realm borrowing. What is left: the symbol-key representation above, `return` on `RegExp String Iterator`, and distinct Web IDL iterator types sharing a prototype and brand. | `src/js/JsValue.hpp` (`PropertyMap`, the part that would become a key), `src/js/JsValue.cpp`, `include/litebird/js/JsBuiltins.hpp`, `src/js/BuiltinsIterator.cpp`, `src/js/BuiltinsArray.cpp`, `src/js/BuiltinsCollections.cpp`, `src/js/BuiltinsRegExp.cpp`, `src/js/BuiltinsString.cpp`, `src/js/JsOps.cpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `include/litebird/js/JsInterpreter.hpp`, `include/litebird/js/Generator.hpp`, `src/js/TypedArray.cpp`, `src/js/DomFormBindings.cpp`, `src/js/DomUrlBindings.cpp` | Phase 63, section 6; Phase 92, finding 98; Phase 531, finding 531; Phase 560, finding 560; Phase 564, finding 564; Phase 573, finding 573; one failing case of `iteration.dat` (`no property is named 'Symbol.iterator' or '@@iterator'`) | The one thing not to undo: `next` belongs to the prototype, and the fast path's permission to skip it is a question asked of the prototype, not an assumption made about the iterator |
| | | | |
| **What the DOM corpus cannot ask**: `getComputedStyle(el).width`/`height` are used values since Phase 188. The SVG DOM is still partial: Phase 214 ([finding 218](docs/findings/218-an-svg-class-name-was-a-string.md)) makes `SVGElement.className` a live `SVGAnimatedString` whose `baseVal` reflects the class attribute; 20/20 answers match Chromium (1/20 before), with identity, mutation, branding and invalid-receiver checks. `animVal` follows the base value because SVG class animation is not implemented. Phase 236 adds `SVGSVGElement.viewBox` as a live `SVGAnimatedRect` (34/34 Chromium probes; [phase](docs/phases/236-svg-viewbox-is-a-live-rectangle.md), [finding](docs/findings/240-svg-viewbox-was-not-an-object.md)); without animation `animVal` follows the base. **Other SVG viewBox-bearing interfaces and `createSVGRect()` are in since Phase 374** ([`docs/phases/374-every-svg-element-was-an-svgelement.md`](docs/phases/374-every-svg-element-was-an-svgelement.md), [finding 374](docs/findings/374-the-svg-elements-were-all-one-interface.md)): the interface table sent every SVG tag but `<svg>` and `<title>` to `SVGElement`, so `SVGGraphicsElement` was registered and never built — `g.constructor.name` was `"SVGElement"` and `getBBox()` was `undefined` on every element, since SVG 2 puts it on `SVGGraphicsElement` (§4.4.2). The table now names the graphics elements, and `viewBox` moved off `SVGSVGElement` onto the five interfaces that include `SVGFitToViewBox` (§4.6.9): `svg`, `symbol`, `marker`, `pattern`, `view`. **The negative half is the part to keep**: SVG 2 §7.7 gives `viewBox` to those five and no others, so `g`, `rect` and `defs` answer `undefined`, and the suite asserts that — a fix that hands `viewBox` to every SVG element fails it. `createSVGRect()` is on `SVGSVGElement` (§5.13.2). **`getBBox()` answered four zeroes until Phase 433** ([`docs/phases/433-getbbox-was-a-layout-box.md`](docs/phases/433-getbbox-was-a-layout-box.md), [finding 433](docs/findings/433-the-box-that-was-never-a-layout.md)): Phase 374 put the method on `SVGGraphicsElement` and the row said it was done, but the getter read `Element::bounding_box()` — the **HTML layout** border box — and an SVG element never gets one, so every shape, container and path answered `0,0,0,0` where Chromium answers the drawn geometry (`rect(1,2,3,4)` → `1,2,3,4`; the `g` over it → `0,0,20,14`; `circle(cx=10 cy=10 r=4)` → `6,6,8,8`). The box now comes from the renderer's own `build_shape_geometry`/`build_svg_path` through the 1×1 sink, so the DOM and the painter cannot measure a shape differently. **Three rules, each measured against Chromium rather than read off §8.10**: the element's own transform is **excluded** while a child's is **included** (`g` over a `rect` translated 100,100 → `0,0,104,106`), stroke is **not** in the box (`stroke-width="20"` changes nothing), and curve bounds are the **curve's, not the control points'** — a real renderer bug the box exposed, `M0 0 C0 100 100 100 100 0` reporting height 100 where Chromium says **75**, and `Q50 100 100 0` 100 where it says **50**, because `build_svg_path` folded every control point in as though the curve passed through it; the extremes are now solved per axis, arcs included. **A percentage resolves against the viewBox when there is one**, not the `width` attribute — `<svg width="200" viewBox="0 0 20 10">` makes a child's `width="50%"` **10** and not 100, which the renderer already did and the new box first got wrong. A degenerate shape keeps its box: `width="0" height="4"` → `[5,5,0,4]`, since `build_shape_geometry` returns false for it (nothing to paint) and the box path answers the line itself. `defs`/`clipPath`/`mask`/`symbol`/gradients/`title`/`desc`/`metadata`/`style`/`script` contribute nothing, the same set `render_element` returns on. **jsdom has no `getBBox` at all**, so the DOM corpus could never have recorded a value that disagreed, and the render corpus had **no SVG page** — `svg_shapes_paint_where_getbbox_says` is the first, asserting a rect, a circle and an arc paint where their geometry says, the arc's rim exactly one pixel above white. Chromium differential `tools/conformance/verify_svg_bbox.py`: **4/27 before, 26/27 after**, the one difference being deliberate — a browser hangs `getBBox` on every SVG element object while SVG 2's table puts it on `SVGGraphicsElement` only, so `defs.getBBox` is `undefined` here and the suite asserts that split. Still open: `getStrokeBBox()` and `getBBox({fill,stroke,markers,clipped})`, `text.getBBox()` (no glyph geometry), `use` references to external documents (SVG viewport instance boxes are measured in Phase 525; shape, group and nested use boxes are resolved in Phase 447, [finding 447](docs/findings/447-the-reference-was-not-in-the-box.md); symbol instances and their viewBox are resolved in Phase 481, [finding 481](docs/findings/481-the-symbol-was-missing-from-the-box.md); Phase 502 ([finding 502](docs/findings/502-zero-geometry-expanded-the-symbol.md)) excludes zero-sided rectangles from symbol unions and clamps negative percentage bases, matching 466/466 measured Chromium cases), and `getCTM()`/`getScreenCTM()` to map a box into the viewport. **`preserveAspectRatio` got its DOM in Phase 381** ([`docs/phases/381-preserve-aspect-ratio-had-no-dom.md`](docs/phases/381-preserve-aspect-ratio-had-no-dom.md), [finding 381](docs/findings/381-the-attribute-the-renderer-read-and-the-dom-did-not.md)): the renderer had parsed the attribute for painting all along, but `SVGPreserveAspectRatio` and `SVGAnimatedPreserveAspectRatio` did not exist, so `svg.preserveAspectRatio` was `undefined`. Both interfaces now exist on the same five `SVGFitToViewBox` elements (the getter lives in `setup_svg_fit_to_view_box`, not a setup of its own, because that is the mixin that carries it), with all 14 constants. **Two rules here look wrong and are not:** a write serializes **both** parts even after `none` — §8.14.4 has no exemption, so `none meet` is written where dropping the redundant `meet` is the tempting bug — and an **invalid** attribute reads back as the initial `xMidYMid meet` (6|1), never as UNKNOWN, because §4.3.6 says an invalid value takes the initial one. The setters throw `TypeError` for `0` (UNKNOWN has no keyword, so it cannot be written either) and past `XMAXYMAX`, after WebIDL's truncation, and `animVal` throws `NoModificationAllowedError` on write. **jsdom disagrees on that last one** — its `animVal` writes straight through to the attribute — and the specification is the reference, recorded in `tests/dom-conformance/README.md` with the four jsdom-`viewBox` places. **The length-valued geometry attributes are objects since Phase 395** ([`docs/phases/395-the-length-attributes-were-undefined.md`](docs/phases/395-the-length-attributes-were-undefined.md), [finding 395](docs/findings/395-the-length-that-forgot-its-unit.md)): every `<length>` geometry attribute was `undefined` — `rect.x`/`y`/`width`/`height`/`rx`/`ry`, `circle.cx`/`cy`/`r`, `ellipse`'s four, `line`'s `x1`…`y2`, `<svg>.x`/`y`/`width`/`height`, `text`/`tspan`'s `x`/`y`, `marker.refX`/`refY`/`markerWidth`/`markerHeight` — and `SVGLength`/`SVGAnimatedLength` did not exist. **The renderer's length parser could not be reused**: it resolves to px, which is right for painting and exactly wrong for `SVGLength`, where `unitType` (7) and `valueInSpecifiedUnits` (5) are what was *written* for `height="5mm"` and only `value` converts (18.898). Two bugs were made and caught here, both recorded in the finding: a non-scalar (`3ch`) was serialized back as `""`, destroying an attribute the DOM can read but not express, and `e` was taken as an exponent marker inside `em`/`ex`, so `7em` threw `SyntaxError` while every other unit worked — the suite now asserts all eleven units as one sequence so that cannot hide again. **There is no reference**: jsdom has no `SVGAnimatedLength`/`SVGLength` at all, so §4.5.2 and §4.6.5 are the only oracle, recorded in `tests/dom-conformance/README.md`. **The text positions are length lists since Phase 410** ([`docs/phases/410-a-text-position-is-a-list.md`](docs/phases/410-a-text-position-is-a-list.md), [finding 410](docs/findings/410-the-list-that-was-a-number.md)): Phase 395 had put `text`/`tspan` in the same table as every other length attribute, so `x="10 20 30"` read as **one** `SVGAnimatedLength` — `numberOfItems` `undefined`, `baseVal.value` **0**, and a write replaced all three positions with one. `SVGLengthList`/`SVGAnimatedLengthList` now exist (§4.5.3, §4.6.3) and the four lists are live views of the attribute: `x.baseVal.getItem(1).value = 99` rewrites `10 20 30` as `10 99 30`, `clear()` removes the attribute rather than setting `""`, and `textPath` — an `SVGTextContentElement`, not a positioning one — answers all four as `undefined`. **Two bugs were caught by asking Chromium, not by reading the spec**: an indexed write takes an `SVGLength` and type-checks it (`list[0] = 5` throws `TypeError` in sloppy code, which a refused write would not), and `SVGLength.value` is in **user units**, so `value = 100` on `x="1cm"` is `2.64583cm` and not `100cm` — Phase 395 had written both setters the same way. `SVGAnimatedNumberList` (`text`'s `rotate`), the point and transform lists (`polygon`/`polyline` `points`, `transform`), `SVGTextContentElement`'s measurement members (`getComputedTextLength` and the rest), `textLength`/`lengthAdjust`, `getCTM()`/`getScreenCTM()`, SVG animation (so `animVal` could differ from `baseVal`), `createSVGLength()`, `SVGAnimatedNumber`/`Enumeration`/`String` beyond `className`, and `em`/`ex` resolving at 16px/8px rather than the computed font size remain open (`tests/dom-conformance/open/dates-and-svg.js`). The style sheet objects landed in Phase 72 (`style.sheet`, `document.styleSheets`, `CSSStyleSheet.cssRules`/`insertRule`/`deleteRule`/`disabled`, `CSSRuleList`, `CSSRule`/`CSSStyleRule`), `CSSMediaRule` in Phase 84, and `CSSKeyframesRule`/`CSSKeyframeRule` in Phase 112 (`docs/phases/112-keyframes-in-the-cssom.md`): `cssRules` now lists every rule the sheet holds, in source order, and `@keyframes` blocks are editable through `name`, `cssRules`, `appendRule`, `deleteRule` and `findRule`. Phase 226 exposes `@font-face` as `CSSFontFaceRule` with live descriptors (25/25 Chromium probes; [phase](docs/phases/226-font-face-rules-in-the-cssom.md), [finding](docs/findings/230-font-face-rules-disappeared-from-the-cssom.md)); descriptor grammars are partial and CSSOM edits do not feed font loading. What is still missing: `CSSImportRule` (an `@import` is dropped when a sheet's text is read), `replace` (the promise, which waits on `@import`), and `CSSKeyframesRule` feeding the animation engine (which still reads `css::StyleSheet::keyframes`, not the CSSOM's model). **`getComputedStyle(el).width`/`height` are used values since Phase 188** ([`docs/phases/188-the-width-nobody-could-read.md`](docs/phases/188-the-width-nobody-could-read.md), [finding 192](docs/findings/192-the-width-was-a-promise-the-layout-never-made.md)): CSSOM's resolved value for those two, and it was the computed one — `width:auto` read `auto` where the block is 784 wide, `width:50%` read `50%` where the box is 392, `max-width` was ignored and `box-sizing: border-box` reported the wrong box. The box is resolved from the layout (which is forced, as a browser does), the reported box follows `box-sizing`, and `display:none`/`contents`, a non-replaced inline box and an element with no box keep the computed value because CSSOM says they should. **A `calc()` percentage is a share of the declaration, done for the two properties that keep their basis in the cascade (Phase 195, [finding 199](docs/findings/199-a-calc-percentage-was-a-share-of-the-viewport.md)).** `font-size` percentages are of the inherited font size and `line-height` percentages of the element's own, and both were being made a share of the **viewport**: `font-size: calc(50% + 2px)` in a 20px paragraph computed to 402px and laid out a 502px line box for one character while `getComputedStyle` (which had the right basis) said `12px`; `line-height: max(100%, 20px)` at 10px laid out an 800px line and `font-size: max(50%, 30px)` fell back to 16px. The basis is now chosen per property in `apply_longhand`, and the reporting side answers the length the layout used instead of quoting the declaration. **Still open:** every *box* length (`width`, `height`, `min-/max-*`, `margin-*`, `padding-*`, the insets) still resolves a `calc()` percentage against the viewport, so `calc(100% - 40px)` in a 600px block lays out 760 wide; a `calc()` of percentages only is already right, because it lands on the plain percentage path layout resolves. Fixing the mixed case means letting a `calc()` keep its percentage through to `LayoutBox::resolve_percentages`, which the ~100 places that read those fields as pixels would have to be taught. A `calc()` nested past the resolver's depth limit still keeps its text (and the previous declaration's box). `new CSSStyleSheet()` and `replaceSync` exist since Phase 111 ([`docs/phases/111-a-sheet-a-script-constructs.md`](docs/phases/111-a-sheet-a-script-constructs.md), finding 126); **adopted style sheets are in since Phase 457** ([`docs/phases/457-adopted-constructable-stylesheets.md`](docs/phases/457-adopted-constructable-stylesheets.md), [finding 457](docs/findings/457-the-sheet-a-script-built-went-nowhere.md)): `document.adoptedStyleSheets` is a live `StyleSheetList` over records the document holds as CSS text, the setter throws `TypeError` for a non-sheet and `NotAllowedError` for an element-owned sheet, every CSSOM edit rewrites the record's text, and both cascades — `getComputedStyle`'s and the layout's — parse it after the document's own sheets, so an adopted sheet styles the page and beats the document's at equal specificity **Phase 525** ([phase](docs/phases/525-use-viewport-boxes.md), [finding](docs/findings/525-the-viewport-was-never-measured.md)) measures SVG viewport references in `<use>` boxes (1254/1254 Chromium); Phase 572 fixes the SVG painter’s use width/height overrides (150/150 Chromium pixel tiles; [phase](docs/phases/572-the-viewport-that-did-not-resize.md), [finding](docs/findings/572-the-use-size-was-discarded.md)). Phase 585 ignores the nested SVG viewport transform in painting to match Chromium (19/19 pixel tiles; [phase](docs/phases/585-nested-svg-transforms.md), [finding](docs/findings/585-the-nested-viewport-moved.md)). Phase 593 measures non-instanced nested viewport boxes (535/535 Chromium; [phase](docs/phases/593-nested-viewport-boxes.md), [finding](docs/findings/593-the-viewport-was-skipped.md)). External references, text/stroke/options, exact transformed curve extrema and layout-dependent outer viewport resolution remain open. | `src/js/Dom*Bindings.cpp`, `src/main.cpp`, `src/shell/` | `docs/phases/72-cssom.md`, `docs/phases/112-keyframes-in-the-cssom.md`; ARCHITECTURE.md, Phase 27, section 12 & Phase 36 | jsdom does no layout, so the first needs a reference of its own before it is built; the DOM corpus cannot record the CSSOM either, so it is asserted in `tests/test_suite.cpp` (`cssom_sheets_rules_insert_amounts_and_fonts`, `cssom_media_rules_and_the_cascade_inside_them`, `keyframes_are_rules_of_the_cssom`) |
| | | | |
| **XML serialization writes `xmlns=""` when it means something, since Phase 360** ([`docs/phases/360-xmlns-empty-is-a-declaration.md`](docs/phases/360-xmlns-empty-is-a-declaration.md), finding 360): `XmlDom.cpp`'s `write_element` suppressed an element's own default namespace declaration whenever the element was already in the default in force -- the standard's redundant-`xmlns` rule, right for every value except the empty one. `xmlns=""` is how an element *leaves* a namespace, so `<root xmlns="" xmlns:foo="urn:bar"/>` serialized as `<root xmlns:foo="urn:bar"/>`, a prefix bound with no statement of why. The declaration is now kept when the default in force is non-empty **and the declaration itself is the empty one**, or when the element declares a prefix of its own; it is still dropped when it says nothing. **Two bugs were found by the fuzzer, not by the WPT number, and both are recorded because the first one passed the entire suite:** (1) the condition read the *element's* namespace instead of the *declaration's*, so a non-empty `xmlns="urn:a"` on an element in no namespace stopped being suppressed and the element read back as a member of `urn:a` -- `make diff-xml` reported **19 of 400 trees no longer round-tripping, against 0 on `main`**, while `make wpt` and `make test` were green; (2) the first repair dereferenced a null `local_default` and segfaulted the fuzzer (`exit status -11`), which the fuzzer printed as "0 trees" rather than as a crash. `tools/fuzz/xml_roundtrip.py`'s own docstring is the rule: `xmlns:p=""` is left out **on purpose** because "no text can carry it". **The neighbouring assertion is a trap, and the reverted attempt is recorded:** making the *parser* accept `xmlns:p=""` as a prefix unbinding (legal in Namespaces in XML **1.1**) breaks the W3C corpus, whose `eduni/namespaces/1.0/023.xml` is that exact document commented "Illegal use of 1.1-style prefix unbinding in 1.0 document"; this engine reads **1.0**, where it is an error, and the suite now asserts the **refusal**. Oracle: `tests/suites/360-xmlns-empty-is-a-declaration.cpp` (six cases, both directions; **reverting the fix fails it**). WPT 9569 -> **9570/9824, 0 unlisted** (`serializer-redundant-xmlns` off `tests/wpt/expected-failures.txt`), `WPT_FLOOR` 9569 -> 9570, **`make diff-xml` 400/400 round-trip**, `make xml-conformance` **1718/1718 unchanged**, 421/421 suites. **Still open:** `serializer-standard-moved` (2) -- the vendored test is behind the 2026-09-01 standard change (an attribute keeps its prefix when possible); the engine already writes the new-standard output and the monolithic suite pins it, the vendored file is byte-identical to upstream HEAD (2026-11-28) with no update merged upstream (web-platform-tests/wpt#64508 open; it covers one of the two subtests, not the ancestor one), so the lines stay in `tests/wpt/expected-failures.txt` until upstream lands the fix and the copy is re-vendored per `tests/wpt/README.md` — there is no attribute-prefix *selection* defect. `serializer-another-tree` (1) and `serializer-not-well-formed` (3) expect output that is not well-formed XML -- the standard's filed-and-open faults (issues 45 and 44), plus two `xml-serialization.xhtml` `PUBLIC`-literal quote cases -- which this engine refuses on purpose | `src/xml/XmlDom.cpp` (`write_element`, `ignore_default_declaration`), `tests/wpt/expected-failures.txt`, `Makefile` (`WPT_FLOOR`), `docs/metrics.json` | `docs/phases/360-xmlns-empty-is-a-declaration.md`, `docs/findings/360-an-empty-namespace-was-tidied-away.md` | A serializer's scoreboard is the round trip, not the assertion count: this change raised WPT and broke the invariant in the same commit. Run `make diff-xml` on any serializer change before believing a number went up |
| | | | |
| **A keyword CSS property checks its grammar since Phase 235** ([`docs/phases/235-a-keyword-with-no-grammar.md`](docs/phases/235-a-keyword-with-no-grammar.md), [finding 239](docs/findings/239-a-keyword-property-was-free-text.md)): a property with no rule in `property_rules()` was free text — `setProperty('cursor','pointy')` stored it and `getPropertyValue`, `cssText` and `getComputedStyle` all handed it back, where a browser drops the declaration. Thirty-five keyword properties now have a `ValueKind::Keyword` rule (`table-layout`, `writing-mode`, `mix-blend-mode`, `object-fit`, `white-space`, `cursor`, `list-style-type`, `justify-content`, `align-items`, `will-change` and the rest), `font-weight` is keywords *or* a number so `700` still passes, and an invalid value is refused at the door. **Done in Phase 244** ([`docs/phases/244-a-function-is-a-grammar-too.md`](docs/phases/244-a-function-is-a-grammar-too.md), [finding 248](docs/findings/248-a-function-value-was-free-text.md)): each of the four has its function grammar — `none | strict | content | [ size || inline-size || layout || style || paint ]` for `contain`, `none | <filter-function>+` for `filter` (blur/hue-rotate/the `<number-percentage>` family/`drop-shadow`/`url(…)`), a comma-separated layer list with a required `<mask-reference>` for `mask`, and `none | url(…) | [ <basic-shape> || <geometry-box> ]` with validated shape arguments for `clip-path`; `will-change` is no longer a keyword rule but takes a comma-separated list of custom idents, so `will-change: transform, opacity` is kept. **Still open:** a `<style>` sheet's declarations are checked by the cascade rather than by this table. | `src/js/DomStyleBindings.cpp`, `tests/suites/235-css-keyword-values.cpp` | [`docs/phases/235-a-keyword-with-no-grammar.md`](docs/phases/235-a-keyword-with-no-grammar.md), [`docs/findings/239-a-keyword-property-was-free-text.md`](docs/findings/239-a-keyword-property-was-free-text.md); CSS Values 4, CSS Display, CSS Text | The suite sets one keyword CSS allows and one value nothing allows for each of 35 properties, and asserts `font-weight: 700` survives |
| | | | |
| **An outline is painted since Phase 202** ([`docs/phases/202-the-ring-nobody-drew.md`](docs/phases/202-the-ring-nobody-drew.md), [finding 206](docs/findings/206-an-outline-was-only-a-report.md)): `outline` was in the CSSOM's shorthand and initial-value tables and in no field of `ComputedStyle`, so `getComputedStyle(el).outlineWidth` answered `5px` for `outline: 5px solid` and the display list held only the box's own rectangle — the report was right and the ink was missing, which is why nothing caught it. The four longhands are fields of the style now (hashed with it), the cascade stores the shorthand and each longhand (`thin`/`medium`/`thick` are 1/3/5px, `currentcolor` is `color`, `outline-style: none` keeps the width and clears the drawn flag), and `emit_chrome` draws one ring over the border box grown by `outline-offset + outline-width`, after the background and the border. Note the geometry: an outline is *outside* the border box, so `outline-offset: 0` shows only the band beyond the edge. **Phase 512** ([`docs/phases/512-border-styles-paint-as-their-style.md`](docs/phases/512-border-styles-paint-as-their-style.md), [finding 512](docs/findings/512-border-style-was-never-painted.md)) paints the border styles themselves, not just the ring: the cascade stores `border-style` per edge (one to four keywords, the longhands, `initial`/`unset` → `none`, `inherit` keeping the parent copy) and the `border` shorthand no longer drops its style component (`border: 2px dashed red` now resolves a style), `DrawBorderCommand` carries per-edge styles, and both backends paint `dotted`/`dashed`/`double`/`groove`/`ridge`/`inset`/`outset` per edge — `groove`/`ridge` split the band in two tones (halfway to black/white, reversed per edge), `inset`/`outset` tint the whole edge — while `none`/`hidden` paint nothing and the ring carries `outline-style` (no ring at all for `none`). **Phase 567** (finding 567) shapes the ring and the border band by the box's corner radius: `BitmapRenderer` reads the `border_radius` `DrawBorderCommand` had always carried and never used (a rounded box painted a square ring), trimming every band pixel to the annulus between the outer curve and the inner one (`border-radius - border-width`, floored at zero) in `set_pixel`, and painting the four corner caps the straight bands cannot reach, so every `border-style` keeps its shape inside the curve; the ring's outer curve is `border-radius + outline-offset + outline-width`, so an offset ring stays concentric rather than square-cornered further out. **Phase 597** (finding 597) splits the shading styles' tones along the corner arc: each corner cap now takes both edges that meet there and divides the corner by its diagonal between them (the miter join), and within each half divides a two-tone band at the radius halfway between the outer curve and the inner one, so `groove`/`ridge` keep their outer/inner tones around the curve and `inset`/`outset` hand the corner from one edge's tone to the other's. **Phase 612** (finding 612) makes the terminal's `dotted` match the bitmap's in pattern and shape: the gap now counts from the box's edge rather than the absolute column, so the pattern is fixed to the box at any column and rides with it on a scroll, and `dotted` is a middle dot rather than the box-drawing quadruple dash, which read as dashes. **Still open:** the terminal backend approximates the compound styles in glyphs (a one-cell border, and `groove`/`ridge`/`inset`/`outset` drawn as `solid`). | `include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`, `include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`, `src/render/BitmapRenderer.cpp`, `src/render/TerminalRenderer.cpp`, `tests/suites/512-border-styles.cpp`, `include/litebird/render/BitmapRenderer.hpp`, `tests/suites/567-outline-ring-follows-the-radius.cpp`, `tests/suites/597-corner-tones-split-along-the-arc.cpp`, `tests/suites/612-terminal-dotted-is-box-relative.cpp` | [`docs/phases/202-the-ring-nobody-drew.md`](docs/phases/202-the-ring-nobody-drew.md), [`docs/findings/206-an-outline-was-only-a-report.md`](docs/findings/206-an-outline-was-only-a-report.md); CSS 2.1 §16.3; Phase 512: [`docs/phases/512-border-styles-paint-as-their-style.md`](docs/phases/512-border-styles-paint-as-their-style.md), [finding 512](docs/findings/512-border-style-was-never-painted.md); CSS 2.1 §8.5.3; Phase 567: [`docs/phases/567-outline-ring-follows-the-radius.md`](docs/phases/567-outline-ring-follows-the-radius.md), [finding 567](docs/findings/567-the-ring-was-square-on-a-round-box.md); Phase 597: [`docs/phases/597-corner-tones-split-along-the-arc.md`](docs/phases/597-corner-tones-split-along-the-arc.md), [finding 597](docs/findings/597-the-corner-cap-was-one-flat-tone.md); Phase 612: [`docs/phases/612-terminal-dotted-is-box-relative.md`](docs/phases/612-terminal-dotted-is-box-relative.md), [finding 612](docs/findings/612-the-terminal-dotted-was-screen-relative.md); CSS Backgrounds 3 §5.2, CSS UI 4 §7.3 | The suite renders to a `BitmapRenderer` and reads pixels: no room taken, offset and `none` honoured, and the same declarations read back through `getComputedStyle` as what was painted. Phase 512 adds ink blocks for every style (dashes, dots, the double band and its gap, the groove/ridge split, the inset/outset per-edge tones, `hidden` silencing, the ring's own style): `make test` 552/552 (596/596 after Phase 567), render-conformance 67/68 with the one recorded AVIF known failure (68 of 68 accounted for), WPT 9570/9824 (no new failure), and Phase 567 adds a pixel block for the ring on a rounded box (square corner clear, straight run and diagonal band painted, inside untouched) and one reftest page, `a_rounded_box_has_a_rounded_ring`: `make test` 596/596 at the phase's commit (612/612 with `main` merged in), render-conformance 68/69 with the one recorded AVIF known failure (69 of 69 accounted for), and Phase 597 adds a pixel block for the tones along the arc (groove/ridge dividing at the middle of the band, inset/outset divided by the corner's diagonal) and one reftest page, `a_shaded_border_splits_its_tones_along_the_arc`: `make test` 627/627 at the phase's commit (628/628 with `main` merged in), render-conformance 71/72 with the one recorded AVIF known failure (72 of 72 accounted for), and Phase 612 adds a terminal suite for the dotted pattern (dots not dash marks, the same marks at an even column as at an odd one): `make test` 638/638 |
| | | | |
| **All three `text-decoration` lines are painted since Phase 217** ([`docs/phases/217-three-lines-one-drawn.md`](docs/phases/217-three-lines-one-drawn.md), [finding 221](docs/findings/221-the-third-decoration-had-nowhere-to-go.md)): `line-through` and `overline` were parsed, carried on every `InlineFragment` and reported by `getComputedStyle`, and drawn by nothing — the inline painter asked only `has_underline()`, and finding 77 had recorded it as open since Phase 71. The two lines were skipped because their *y* had no honest source: the underline sat at `rect.height - 0.08em`, a fraction of the line box rather than of the face. `FontRenderer::decoration_lines` now rasterises `'x'` and `'H'` at the pixel size the painter will use and returns the face's x-height and cap height, so `line-through` runs through the x-height, `overline` at the cap height, and the underline half a descent under the baseline. Both text paths call the one helper, including the stand-alone text node that held no decoration at all. **Phase 611** ([`docs/phases/611-text-decoration-style-colour-thickness.md`](docs/phases/611-text-decoration-style-colour-thickness.md), finding 611) reads `text-decoration-line`, `-style`, `-color` and `-thickness`, and the shorthand's full grammar, and paints each line in the style, colour and thickness the element computed. **Still open:** `text-underline-position`/`-offset` are unparsed; `inherit` is not taken from the parent for the decoration longhands; decoration does not propagate from a block to inline descendants; adjacent fragments of one line get separate rectangles rather than a merged one; `wavy` is sampled, not curved. | `src/render/PaintCommand.cpp`, `src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`, `src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`, `src/css/CssParser.cpp`, `src/layout/LayoutBox.cpp`, `tests/test_suite.cpp` | [`docs/phases/217-three-lines-one-drawn.md`](docs/phases/217-three-lines-one-drawn.md), [`docs/findings/221-the-third-decoration-had-nowhere-to-go.md`](docs/findings/221-the-third-decoration-had-nowhere-to-go.md), CSS Text Decoration 3 §2, finding 77; [Phase 611](docs/phases/611-text-decoration-style-colour-thickness.md), [finding 611](docs/findings/611-the-decoration-longhands-were-dropped.md) | The suite counts decoration rectangles in the display list (three, not one) and checks each against its own box's baseline arithmetic and against `decoration_lines`; it fails at `lines.size() == 3` with the painter reverted |
| | | | |
| **General vertical margin collapse is done (Phase 376); full root layout box and non-gradient `background-image` remain open.** Phase 152 positioned the body and handled a limited nonempty first-child top-margin chain; Phase 166 made HTML root margins move the body even though the root still has no full layout box. **Phase 170** (`docs/phases/170-canvas-background-from-the-root.md`, finding 175) propagates a solid root/body color to the canvas, including alpha, scrolling and transparent iframes. **Phase 190** (`docs/phases/190-display-contents-has-no-box.md`, finding 194) implements `display:contents` — the element makes no box and its children splice into the parent with the parent's style — and closes the row's one **regression**: a boxless body no longer colours the canvas, because the canvas source must now own a box. A `display:contents` flex/grid child and a spliced table are implemented but unmeasured against Chromium. **Phase 238** cleared `inline_body_honors_its_default_horizontal_margin` and **Phase 264** (`docs/phases/264-css-table-columns-pre-visibility-opacity-and-gradients.md`, finding 268) cleared the four remaining paint/style entries (`hidden_body_children_do_not_paint_but_canvas_does`, `inline_body_under_a_translucent_inline_child`, `root_opacity_applies_to_the_document_paint`, `root_background_image_blocks_body_propagation`). **Phase 376** ([`docs/phases/376-general-vertical-margin-collapse.md`](docs/phases/376-general-vertical-margin-collapse.md), [finding 376](docs/findings/376-margins-did-not-collapse.md)) replaces the Phase 152 post-hoc `top_chain` shortcut with general CSS 2.1 §8.3.1 & §9.5.2 vertical margin collapse inside `LayoutBox::layout_block()` via a two-component `MarginStrut { positive, negative }` (sibling, self-collapsing empty blocks and empty-IFC blocks, parent-top and parent-bottom collapse, BFC/flex/grid/border/padding/`height`/`min-height`/`max-height` barriers, and float/clearance interactions), removing `known_failure` from `an_empty_first_block_collapses_with_the_following_margin`: the 41-page body corpus (131 independently Chromium-verified assertions) now stands at **41/41 passing (0 known failures)** and all 30 Chromium-derived geometry cases plus `tests/suites/376-css-vertical-margin-collapse.cpp` pass (`442/442` engine suites). Still open: full `<html>` root layout box and non-linear-gradient `background-image` (`url()`, `radial-gradient()`, `background-size`/`position`/`repeat`). | `include/litebird/layout/LayoutBox.hpp`, `src/layout/LayoutTree.cpp`, `src/layout/LayoutBox.cpp`, `src/render/PaintCommand.cpp`, `include/litebird/css/StyleResolver.hpp` | Phase 152 / finding 157; Phase 166 / finding 171; Phase 170 / finding 175; Phase 264 / finding 268; Phase 376 / finding 376 | Treat full root layout and non-gradient background images as separable work. Preserve all 41/41 body-origin reftests (131 assertions) and `sizeof(LayoutBox) < 400`. The UA body-white normalizer in the resolver header should be removed together with the original declaration once `src/css/StyleResolver.cpp` is no longer claimed |
| | | | |
| **Terminal viewport clipping and ink** (Phase 183, finding 187): borders, shadows and text honor rectangular clips; borders, focus outlines and shadows no longer clamp wholly offscreen geometry onto the viewport, and per-side colors and alpha are retained. `tools/conformance/verify_terminal_clipping.py` decodes the public ANSI output and checks 26 hand-specified grids (2/26 before, 26/26 after), including an empty viewport that used to crash. **Phase 203** (`docs/phases/203-page-text-cannot-command-the-terminal.md`, finding 207) ensures page-text cell output cannot emit control bytes; **Phase 241** (`docs/phases/241-a-terminal-cell-is-a-character.md`, finding 245) made that rule a character rule rather than a byte rule: a cell holds a UTF-8 grapheme cluster and its column width, a combining mark or zero-width joiner joins the cell before it (UAX #29), a wide character (UAX #11 W/F, from `tools/gen_terminal_width_tables.py`) takes two columns and its second column is not written because the terminal advances over it, and C0/DEL/C1/U+2028/U+2029 plus malformed UTF-8 become U+FFFD one per undecodable byte instead of `?` one per byte. The conformance file now checks 31 hand-specified grids (26/31 before, 31/31 after), and an 80-column render is exactly 80 columns per row by Python's independent East_Asian_Width count. **Phase 598** ([phase](docs/phases/598-terminal-flags-are-regional-indicator-pairs.md), [finding](docs/findings/598-the-flag-was-two-narrow-letters.md)) implements the adjacent regional-indicator clause: GB12/GB13 pair RI runs by parity (`RI RI / RI RI`), a completed flag takes two columns although either indicator is narrow, and placement asks the completed cluster for width rather than the last extension examined. The three new independently decoded ANSI grids fail on the old renderer while its 31 existing grids stay green; the verifier is now **34/34**, and the standalone suite checks parity plus whole-cluster clipping at both viewport edges. **Phase 212** (`docs/phases/212-shell-frame-text-cannot-command-the-terminal.md`, finding 216) sanitizes URL, focused tag/ID and status text at the shell ANSI frame boundary, keeping stored navigation and DOM data intact. **Phase 248** ([finding 252](docs/findings/252-worker-error-terminal-control.md)) sanitizes the default unhandled worker-error diagnostic, while preserving the ErrorEvent message; the real CLI verifier passes 3/3, up from 2/3. **Phase 269** ([finding 283](docs/findings/283-js-error-terminal-control.md)) sanitizes uncaught JS and unhandled rejection diagnostics without changing thrown values or events; the CLI verifier passes 6/6, up from 2/6. **Phase 368** ([finding 368](docs/findings/368-page-text-could-command-the-terminal.md)) found the dumps were the one path left: `--dump-dom` printed a page's title, attributes, text nodes and comments exactly as written, so `<title>OK&#27;]0;OWNED&#7;` retitled the window and `&#27;]52;` rewrote the clipboard. `terminal_safe` (`src/common/TerminalText.cpp`) replaces every byte a terminal acts on — `ESC`, `BEL`, `CR`, the other C0, `DEL`, and the 8-bit CSI/OSC/DCS — with U+FFFD and keeps a tab, a newline and every byte of well-formed UTF-8, so an ordinary page's dump is byte for byte unchanged; it is applied to `--dump-dom` only, **not** to `--dump-dom-webplatform`, which is the html5lib corpus's data format — filtering that broke `plain-text-unsafe.dat` case #0, whose expected tree keeps a carriage return as two lines, and `make conformance` went 1973/1973 → 1972/1973; `make verify-page-text-terminal-safety` runs the real CLI over a page with an instruction in each of the four fields and passes 21/21, 17/21 with the dumps as they were, and pins the split (the corpus dump keeps its `\r`, the human one does not).**Phase 365** ([finding 365](docs/findings/365-cli-error-terminal-control.md)) sanitizes CLI file-open and navigation-error diagnostics, including a hostile HTTP response; the real-CLI verifier passes 8/8, up from 2/8, without changing paths or loader responses. **Phase 379** ([finding 379](docs/findings/379-css-paint-terminal-control.md)) filters CSS declaration names and values and paint text, and hardens `terminal_safe` against UTF-8 C1 controls and malformed sequences; its verifier passes 13/13, up from 6/13. **Phase 387** ([finding 387](docs/findings/387-console-terminal-control.md)) filters page-controlled console arguments and count labels in the interpreter and the independent VM while preserving script values, counter keys and program-owned ANSI decoration; the real CLI verifier passes 7/7, up from 2/7. Redirected console streams are filtered too. **Phase 402** ([finding 402](docs/findings/402-bytecode-terminal-control.md)) filters bytecode disassembly names and constants and both CLI compiler diagnostics without changing the compiled values; its real-CLI verifier passes 10/10, up from 3/10. **Phase 424** ([finding 424](docs/findings/424-cli-echo-terminal-control.md)) filters REPL results and CLI echoes of program name, render output paths and GUI initial page while keeping the values, actual paths, navigation and own ANSI unchanged; the real-process verifier passes 16/16, up from 7/16. **Phase 439** ([finding 439](docs/findings/439-layout-terminal-control.md)) filters element IDs and both text branches in human layout dumps without changing DOM or layout data; its real-CLI verifier passes 9/9, up from 6/9. **Phase 529** ([finding 529](docs/findings/529-xml-diagnostic-terminal-control.md)) filters document-controlled XML encoding-declaration text in both `--xml-canonical` and `--xml-events` CLI diagnostics via `terminal_safe`, without changing `XmlError`, parser behavior or canonical/event output; `make verify-xml-diagnostic-terminal-safety` captures the real CLI and passes 4/4 checks. **Still open:** ambiguous-width characters take one column (CJK ambiguous mode not modelled), and sequences needing the full UAX #29 class table are drawn as separate cells; the filter assumes a UTF-8 terminal, and tabs and newlines are retained, so log-line spoofing is not prevented; other direct terminal writes and terminal input/prompt echo, cell-origin rather than pixel clipping, rounded corners, shadow blur, and focus-ring marks being painted before later content can overwrite them | `src/render/TerminalRenderer.cpp`, `include/litebird/render/TerminalRenderer.hpp`, `src/render/TerminalWidthTables.cpp`, `tools/gen_terminal_width_tables.py`, `tools/conformance/verify_terminal_clipping.py`, `tools/conformance/terminal_clipping_fixture.cpp`, `tests/suites/598-terminal-flags-are-regional-indicator-pairs.cpp` | `docs/phases/183-terminal-ink-stays-in-the-viewport.md`, `docs/findings/187-terminal-ink-crossed-the-clip.md`, `docs/phases/368-the-pages-text-is-not-an-instruction.md`, `docs/findings/368-page-text-could-command-the-terminal.md`, `docs/phases/598-terminal-flags-are-regional-indicator-pairs.md`, `docs/findings/598-the-flag-was-two-narrow-letters.md` | Terminal cell checks are not a browser screenshot oracle; retain the two pre-existing rectangle/image controls and exercise the real HTML/display-list path |
| | | | |
| **GC leak audit & native-capture tracing** **Phase 602** ([notes](docs/phases/602-mapped-arguments-tracing.md)) traces and counts the mapped arguments scope, fixing the sloppy direct-eval/arguments cycle from Phase 586; three new residue cases are flat, and escaped bindings survive forced collection. A shared exotic remains conservatively rooted until its extra owners go away.  (automatic safe-point scheduling landed in Phase 145, finding 150 — churn loops now stay flat at ~18 MiB RSS without calling `gc()`; Phase 605 runs the churn loop 40,000 iterations, because every page and every worker a suite makes leaves one realm's worth of standing cells for ever and at 20,000 the loop's second collection sat one realm away from not fitting). **A bound function no longer leaks its target:** Phase 168 (finding 173) found that `bind` kept the target, the bound `this` and the bound arguments inside the `std::function` the collector cannot look into, plus a fourth copy in `Extra::bound_target` that was never counted, so every bound function's payload read `owners` greater than `seen` and was rooted for ever. What an entry point needs is now `Extra::captured`, counted and marked like any other reference and read through `JsValue::current_captured()`; `o.b = f.bind(o)` and `o.b = f.bind(null)` are both flat over 2,000 iterations. **Phase 227 (`docs/phases/227-the-gc-row-counted-a-queue.md`, finding 231) found the three claims this row used to carry were all false.** The row said a promise reaction was "still two cells an iteration, and `then(f).then(g)` four". Both numbers reproduce, and neither is a leak: a queued reaction is work outstanding, rooted by the microtask queue on purpose, and counting `alive_cells` at the bottom of the loop measures the queue's depth. 2,000 iterations measure +8,000 cells mid-loop and **+1** after one task turn, and the drain is what does it — a leak cannot release 8,000 cells, a queue must. **Phase 261 (`docs/phases/261-four-shapes-the-residue-harness-did-not-have.md`, finding 265) added four generator shapes to `tools/conformance/verify_gc_residue.py` as `known` defects:** every generator leaked 7–8 cells per iteration and died at **15,730** with `RangeError: Too many suspended functions: out of threads`. **Phase 363 ([`docs/phases/363-generators-give-their-threads-back.md`](docs/phases/363-generators-give-their-threads-back.md), [finding 363](docs/findings/363-generators-kept-their-frames-and-threads-alive.md)) fixed the generator frame and thread leak:** `spawn_frame` now launches its OS worker thread lazily on first `.next()`/`.throw()`, generator objects are the sole `cell->internal` owners of `GeneratorData` with `.next`/`.return`/`.throw` capturing the generator object via `Extra::captured`, `Heap::count_environment` and generator `trace_extra` trace and account for `frame_env`, parked `ScopeStack` entries, and value slots, `m_generators` and `ScopeStackRegistry` no longer root parked non-coroutine generators unconditionally, `reap()` clears `frame_env` and runs on uncaught throws as well as completion, and GC teardown unwinds parked threads with `run_finalizers = false` so dropped generators do not execute `finally` or `IteratorClose`. All four `known` tags are removed and three more shapes (`generator-suspended-in-for-let`, `generator-throws`, `async-generator-dropped`) are added; `tools/conformance/verify_gc_residue.py` is now **flat: 22 of 22 cases** (0 known, 0 drift; release and ASan+UBSan), and 20,000 live unstarted, 20,000 GC-reclaimed suspended, 20,000 finished, and 20,000 throwing generators all pass without hitting thread limits. The row's second claim, that pending timers were suspect, is answered by the same run: a pending timer roots its callback because that is what a pending timer is, and both firing and clearing give the cells back. The third, the native-capture audit, is done statically: of 181 `make_native_function` sites every by-value `JsValue` capture goes through `set_payload_captured` except `map_inst`/`set_inst` in `src/js/VM.cpp`, where the captured instance and its accessor are built together and share a lifetime by construction. **Resolved in Phase 522 (finding 522):** the clause above was measured and cleared — the aborted patched generator leaves nothing behind, and this phase's suite pins that shape flat. What the 38,049 had caught is `settle()`'s unhandled-rejection report task, which captured the promise and rooted its result on the process-wide event loop: every rejection a dead interpreter left behind stayed marked until a tick that might never come (2,049 cells for 2,000 rejected promises, about 50 for one — and any suite that rejects promises taxed every later GC measurement). The task now holds the promise weakly and roots nothing; a report for a promise the program can no longer reach is skipped, a report for one a script can still see fires at the same moment as before, and `tests/suites/522-a-rejected-promise-does-not-outlive-its-interpreter.cpp` pins both **Phase 430 ([`docs/phases/430-a-promise-reaction-is-rooted-not-guessed.md`](docs/phases/430-a-promise-reaction-is-rooted-not-guessed.md), [finding 430](docs/findings/430-a-promise-reaction-is-rooted-not-guessed.md)) removed the `holders > 3` heuristic:** `Promise::trace_extra` no longer guesses from `use_count()` whether a promise’s reactions are native-rooted; it traces the stored result and handlers when the cell is reached. A pending promise with reactions is rooted through the pending-promise registry (weak `PromiseData` entries; the root provider pushes the result, `on_fulfilled`/`on_rejected`/`resolve`/`reject` and `keep_alive` while it is pending and has handlers, and settled entries are discarded during root tracing or amortized registry cleanup), and each resolving pair shares a `ResolverState` whose strong reference to the `PromiseData` is dropped by `settle()`, so a resolver retained after settlement is inert. `make test` 491/491; JavaScript conformance 1153/1158 (floor met); `tools/conformance/verify_gc_residue.py` flat: 22 of 22 cases. | `src/js/Heap.cpp`, `src/js/Promise.cpp`, `src/js/EventLoop.cpp`, `src/js/JsEval.cpp`, `src/js/JsInterpreter.cpp`, `src/js/JsOps.cpp`, `include/litebird/js/Generator.hpp`, `tools/conformance/verify_gc_residue.py`, and native-function / binding captures | Known gaps, 4; ARCHITECTURE.md, Phase 34, section 9; one failing case of `tests/js-conformance/prototypes.dat`; Phase 145, finding 150; [Phase 168](docs/phases/168-a-capture-the-collector-could-not-see.md), [finding 173](docs/findings/173-a-bound-function-made-its-own-target-immortal.md), [Phase 227](docs/phases/227-the-gc-row-counted-a-queue.md), [finding 231](docs/findings/231-the-leak-was-the-queue-s-depth.md), [Phase 261](docs/phases/261-four-shapes-the-residue-harness-did-not-have.md), [finding 265](docs/findings/265-the-thread-a-generator-never-gave-back.md), [Phase 363](docs/phases/363-generators-give-their-threads-back.md), [finding 363](docs/findings/363-generators-kept-their-frames-and-threads-alive.md), [Phase 430](docs/phases/430-a-promise-reaction-is-rooted-not-guessed.md), [finding 430](docs/findings/430-a-promise-reaction-is-rooted-not-guessed.md) | Touches native function captures, the DOM bindings included: not beside a row that changes `src/js/Dom*Bindings.cpp`. Measure residue at two sizes, never at the bottom of a loop: a mid-loop count reads the queue |
| | | | |
| **HTTPS certificate test coverage remains partial.** Phase 148 (`docs/findings/153-every-certificate-refusal-said-the-same-thing.md`) fixed the part of this that hid the rest: the engine discarded `SSL_get_verify_result`, so every refusal read `TLS handshake or certificate verification failed` and a fixture that failed for the wrong reason passed as any other rejection. Both harnesses now hold each fixture to the reason it was built with, and the loader and the `wss://` path print `certificate verification failed (code N, name)`. Each net was run against the unfixed engine before the fix went in, and both went red (14 of 20 HTTPS cases, 3 of 32 WebSocket checks). Phase 89 fixed IP-literal identity checks and Phase 100 (`docs/phases/100-https-certificate-chains-dates-and-ipv6.md`) grew the fixtures to twenty, cross-checked against Python ssl: a chain through an intermediate (trusted, intermediate missing, intermediate `CA:FALSE`), dates (expired leaf, not-yet-valid leaf, expired intermediate), IPv6 literals in compressed and expanded form with the wrong address family written both ways, and SNI (a name for a DNS host, none at a literal URL — the fixture asserts what the engine sent). No engine change was needed: those checks are OpenSSL's and Phase 89's parameters were already right. What remains open is revocation (OCSP/CRL), pinning, TLS 1.3 resumption, and the fact that the oracle is the same OpenSSL library, not an independent TLS stack | `tools/security/verify_https.py` | `docs/phases/89-https-certificate-identity.md`, `docs/findings/95-https-ip-identity.md`, `docs/phases/100-https-certificate-chains-dates-and-ipv6.md`, `docs/findings/106-the-tls-fixtures-never-chained.md`, `docs/findings/153-every-certificate-refusal-said-the-same-thing.md` | Python ssl is an independent client using the same OpenSSL library, not an independent TLS implementation. Phase 258 enables partial-chain trust for HTTPS: a trusted intermediate or leaf can anchor a chain, but identity and dates still apply (27 HTTPS cases, 6 Node comparisons; [phase](docs/phases/258-an-https-trust-anchor-need-not-be-a-root.md), [finding](docs/findings/262-a-trusted-intermediate-was-not-a-trust-anchor.md)). Phase 263 gives WSS the same partial-chain policy, including HTTP CONNECT, with 11 new cases (61 WSS checks total; [phase](docs/phases/263-a-wss-trust-anchor-need-not-be-a-root.md), [finding](docs/findings/267-a-wss-chain-could-not-stop-at-a-trusted-intermediate.md)); Python and Node are separate clients but both use OpenSSL |
| | | | |
| **WebSocket binary frames, `permessage-deflate`, typed event delivery, and HTTP CONNECT tunneling for `wss://` are done.** Phase 90 landed authenticated `wss://` TLS (OpenSSL 3 CA/SNI/DNS+IP SAN), Fetch `Origin` & mixed-content enforcement, relative URL resolution, live JS accessors, synchronous validation, CSPRNG keys/masks, RFC 6455/3629 framing/UTF-8 checks, `poll()` + wake-pipe I/O, and exit thread join; Phase 117 added upgrade cookies (`ws` matched as `http`, `wss` as `https`, `Set-Cookie` on `101` stored); Phase 161 (`docs/phases/161-websocket-binary-frames.md`, finding 166) landed binary frame exposure (`send(ArrayBuffer | TypedArray | DataView | Blob | File)`, live `binaryType` `"blob"`/`"arraybuffer"`, `new Blob([BufferSource])`). **Phase 169 (`docs/phases/169-websocket-permessage-deflate.md`, finding 174)** landed RFC 7692 `permessage-deflate`: zero-dependency streaming `Deflate::DeflateStream` / `Deflate::InflateStream` (`window_bits` 9..15 enforcement, context takeover & reset, stored-block fallback, decompression-bomb cap), `Sec-WebSocket-Extensions: permessage-deflate; client_max_window_bits` offer + fail-closed §7.1 validation reflected on `ws.extensions`, I/O-thread compression/decompression for text/binary/fragmented frames (`RSV1=1`, control frames `RSV1=0`), `1009` on >16 MiB bombs, `1002` on invalid `RSV1`/DEFLATE, and `1007` on post-inflate invalid UTF-8 (`make security-websocket`, 38/38 including 3 `wss://` Python `zlib` checks; `websocket_permessage_deflate_rfc7692`). **Phase 187** ([`docs/phases/187-websocket-message-and-close-events.md`](docs/phases/187-websocket-message-and-close-events.md), finding 191) gives `message` callbacks a real `MessageEvent` and `close` callbacks a `CloseEvent`, with trusted target/currentTarget state. The interface constructors already existed; WebSocket delivery had bypassed them and built plain objects. Worker message delivery and WebSocket `open`/`error` events were not changed by Phase 187. **Phase 205** ([`docs/phases/205-websocket-open-and-error-events.md`](docs/phases/205-websocket-open-and-error-events.md), finding 209) constructs trusted generic `Event` instances for WebSocket `open` and `error` callbacks, with target/currentTarget, AT_TARGET phase and a one-target composed path during dispatch; the existing `error.message` diagnostic expando is preserved. **Phase 242** ([`docs/phases/242-websocket-connect-tunneling.md`](docs/phases/242-websocket-connect-tunneling.md), finding 246) routes `wss://` through an HTTP CONNECT tunnel selected from `HTTPS_PROXY` / `https_proxy` (falling back to `ALL_PROXY` / `all_proxy`), honors host/domain/port `NO_PROXY` / `no_proxy` bypasses, and starts the existing target-host-verified TLS handshake only after a valid 2xx response; invalid proxy configuration and refusals such as 407 fail closed. **Phase 492** ([`docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`](docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md), [finding 492](docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md)) extends `CONNECT` tunneling to plain `ws://` via `HTTP_PROXY` / `http_proxy` (or `ALL_PROXY` / `all_proxy`, ignoring `HTTPS_PROXY`) and `NO_PROXY` / `no_proxy`, and adds a bounded 3-attempt Basic/Digest `407` retry loop (`stale=true`, `nextnonce`, credential/nonce erasure on refusal) shared via `ResourceLoader::resolve_proxy_connect_407` / `note_proxy_connect_success` (`make security-websocket`, 64/64; `tests/suites/492-http-websocket-proxy-routing.cpp`). **Still open:** `WebSocket.prototype` remains tracked in the host-constructor row above, and TLS directly to an `https://` proxy remains out of scope | `src/net/WebSocket.cpp`, `include/litebird/net/WebSocket.hpp`, `src/net/Deflate.cpp`, `include/litebird/net/Deflate.hpp`, `tools/security/verify_websocket.py`, `tests/suites/242-websocket-connect-tunneling.cpp`, `tests/suites/492-http-websocket-proxy-routing.cpp` | Phase 90 / finding 96 (`docs/phases/90-websocket-tls-fetch-policy-and-frames.md`, `docs/findings/96-websocket-tls-origin-and-framing.md`), Phase 117 / finding 122 (`docs/phases/117-cookies-on-the-websocket-upgrade.md`, `docs/findings/122-a-websocket-had-no-cookies.md`), Phase 161 / finding 166 (`docs/phases/161-websocket-binary-frames.md`, `docs/findings/166-websocket-discarded-binary-frame-type.md`), Phase 169 / finding 174 (`docs/phases/169-websocket-permessage-deflate.md`, `docs/findings/174-websocket-rejected-permessage-deflate.md`), Phase 187 / finding 191 (`docs/phases/187-websocket-message-and-close-events.md`, `docs/findings/191-websocket-events-were-plain-objects.md`), Phase 205 / finding 209 (`docs/phases/205-websocket-open-and-error-events.md`, `docs/findings/209-websocket-open-and-error-events-were-plain-objects.md`), Phase 242 / finding 246 (`docs/phases/242-websocket-connect-tunneling.md`, `docs/findings/246-websocket-could-not-use-a-proxy.md`), Phase 492 / finding 492 (`docs/phases/492-http-https-websocket-proxy-routing-and-digest-407.md`, `docs/findings/492-http-https-websocket-proxy-routing-and-digest-407.md`) | Binary frames, `permessage-deflate`, typed `message`/`close`/`open`/`error` event delivery, and `ws://`/`wss://` HTTP CONNECT tunneling + proxy `407` auth are done; TLS directly to an `https://` proxy remains out of scope |
| | | | |
| **What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.** Phase 106 supplied `ArrayBuffer` and the nine typed arrays; Phase 126 (`docs/phases/126-a-dataview-and-the-iterating-half.md`, finding 131) added `DataView` and the thirteen iterating `%TypedArray%.prototype` methods; Phase 157 (`docs/phases/157-arraybuffer-transfer-and-resize.md`, finding 162) added ES2024 `transfer()`, `transferToFixedLength()`, `detached`, `{ maxByteLength }`, `resizable`, `maxByteLength`, `resize()`, prototype accessors, and length-tracking / out-of-bounds views (+287 test262 passes, 0 lost); Phase 177 ([`docs/phases/177-the-element-was-never-asked.md`](docs/phases/177-the-element-was-never-asked.md), finding 181) made `%TypedArray%.prototype.toLocaleString` ask every element for its own `toLocaleString` with the boxed element as `this` (it printed the numbers itself, so `Number.prototype.toLocaleString = () => "X"` left `new Uint8Array([1,2]).toLocaleString()` as "1,2"), kept it a separate receiver-validating function as §23.2.3.29 requires, read `[[ArrayLength]]` rather than a redefinable `length` property, and made `%TypedArray%.prototype.toString` *be* `Array.prototype.toString` (§23.2.3.30) (+14 over all of `built-ins/TypedArray`+`built-ins/Array`, 0 lost). **Phase 380 ([finding 380](docs/findings/380-two-methods-the-typed-array-never-had.md)) added the two methods this row's own audit had missed:** `%TypedArray%.prototype.findLast` and `.findLastIndex` (ES2023 §23.2.3.10/§23.2.3.11) answered `undefined` — found by asking all 34 method names of §23.2.3 for their type on a `Uint8Array` and listing what was not a function, while `Array.prototype` has had both since the ES2023 family. Both now walk downwards and short-circuit at the first match; 21 assertions against Node v22.22.3's answers, red on the forward walk and on an off-by-direction index. **Still open:** `BigInt64`/`BigUint64` on a `DataView` (needs `BigInt`) and `SharedArrayBuffer`. **Phase 482** added `ArrayBuffer.prototype.transferToImmutable` and the `immutable` accessor, with immutable bytes and typed-array write refusal ([phase](docs/phases/482-arraybuffer-transfer-to-immutable.md), [finding](docs/findings/482-transfer-left-an-immutable-buffer-writable.md)); this is the Stage 2.7 TC39 proposal, not an ES2025 feature. **Not a gap: `Symbol.species`.** The 2025 edition removed `@@species` from `%TypedArray%` (tc39/ecma262#3450), so `TypedArray[Symbol.species]` is `undefined` and `.map`/`.slice` build from the receiver's own constructor; Node v22.22.3 does the same, which was measured rather than assumed. | `src/js/TypedArray.cpp`, `include/litebird/js/TypedArray.hpp`, `tests/test_suite.cpp` | `docs/phases/106-typed-arrays-and-arraybuffer.md` section 4, `docs/phases/126-a-dataview-and-the-iterating-half.md`, `docs/phases/157-arraybuffer-transfer-and-resize.md`, `docs/findings/162-a-buffer-checked-detached-and-could-never-be-detached.md`, `docs/phases/177-the-element-was-never-asked.md` | Additive: the byte order and detachment rules are asserted against Node.js v22.22.3 and test262 (`2e58f87d8350`) |
| | | | |
| **A built-in constructor refuses a call since Phase 396** ([`docs/phases/396-constructors-need-new.md`](docs/phases/396-constructors-need-new.md), [finding 396](docs/findings/396-nothing-checked-for-new.md)): fifteen constructors were ordinary functions, so `Map()`, `Set()`, `WeakMap()`, `WeakSet()`, `ArrayBuffer(8)`, `DataView(buffer)` and the nine typed arrays — `Uint8Array(4)` among them — quietly made an object where every other engine throws. §10.2.1.1 and §24.1.1.1 make them constructible and **not callable**; they now answer `TypeError: Constructor <name> requires 'new'`, V8's words word for word, measured against Node v22.22.3 rather than assumed. The check is `JsValue::current_requires_new()`, which is `!current_is_construct()` today and is named separately because that is *not* the same question as "was there a `new` in the source": every `[[Construct]]` sets `is_construct` — plain `new`, a derived `class M extends Map`, `Reflect.construct(M, args)`, `Reflect.construct` with another `new.target`, and `super()` — and a guard written against the source would refuse the third. `Array`, `Object`, `Date`, `RegExp`, `Error`, `Function`, `Number`, `String`, `Boolean` and `Symbol` are callable on purpose and the suite asserts all ten. **The general lesson:** a built-in that starts refusing a call breaks every C++ site that reached it through `[[Call]]`, and the compiler says nothing — `ImageData`'s pixel array (`DomHtmlBindings.cpp`, caught by suite 237) and four `Uint8Array` views in `DomCryptoBindings.cpp` both threw until they became `js_construct`. The audit is a grep for `js_call(<constructor>, …)`. `make test` 450 → **451**; test262 15,153 → 15,153 (0 moved, 0 lost); js-conformance 1,152/1,158 and dom-conformance 678/678 unchanged. **Still open:** `WeakRef`, `FinalizationRegistry`, `SharedArrayBuffer`, `BigInt64Array` and `BigUint64Array` do not exist yet and each needs this guard when it arrives | `src/js/TypedArray.cpp`, `src/js/BuiltinsCollections.cpp`, `src/js/JsValue.cpp`, `include/litebird/js/JsValue.hpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomCryptoBindings.cpp` | [`docs/phases/396-constructors-need-new.md`](docs/phases/396-constructors-need-new.md), [`docs/findings/396-nothing-checked-for-new.md`](docs/findings/396-nothing-checked-for-new.md); §10.2.1.1, §24.1.1.1, §23.2.5.1 | Found while auditing the `DataView` / `%TypedArray%.prototype` row above, which asks about `new DataView(b)` and never about `DataView(b)`. Fifteen messages compared byte for byte with Node v22.22.3's |
| | | | |
| **A canvas has an origin-clean flag since Phase 237, and `drawImage` is what can taint it.** `HTMLCanvasElement.toDataURL()` (Phase 144) hands a script every pixel the canvas holds, which the standard allows only while the bitmap is origin-clean (HTML §4.12.5.1). The row used to say the flag had "no input" because `drawImage`, `ImageBitmap`/`createImageBitmap` and `Response.arrayBuffer()` did not exist; two of those had since landed, and the input it had not considered was `<img>` — the renderer was already fetching and decoding image pixels under a CORS-aware request context and recording whether the response crossed an origin. **Phase 237** (`docs/phases/237-the-canvas-that-drew-a-cross-origin-image.md`, finding 241) binds `drawImage` (3-, 5- and 9-argument forms, sources: canvas, `ImageBitmap`, decoded `<img>`) and writes the flag the row refused to fake: drawing a source that is not CORS-same-origin clears it, `toDataURL()` then throws `SecurityError`, and setting `width`/`height` gives the canvas a new bitmap and with it a clean flag. The origin is carried fetch → element (`Element::m_image_source_cross_origin`, set once by `load_image_for_element` from `ResourceResponse::cross_origin`) → `ImageBitmap` → destination, so a tainted canvas cannot be laundered through a bitmap. Two bugs came out with it: `createImageBitmap(canvas)` built a bitmap of zeroed pixels instead of copying the canvas, and nothing connected the decoded cross-origin pixels to the serializer. The suite serves one PNG from two origin roots and requires **opposite** answers on the two pages — `SecurityError` from the cross-origin one, real pixels from the same-origin one — because a flag that is always true and a flag that is never true both pass a single-page test; both were injected and both fail it. **Phase 262** (`docs/phases/262-the-canvas-makes-its-blob.md`, finding 266) then added the second door: `HTMLCanvasElement.toBlob(callback, type, quality)` serializes the same bitmap into a `Blob` (`image/png` only, like `toDataURL()`), throws `SecurityError` synchronously on an unclean bitmap, fires the callback in its own task with `null` whenever the encoding fails, and `TypeError` for a missing or non-callable callback. The Phase 153 write-up and finding 158 describe a landing that was not in the tree (no binding, no `canvas_to_blob_is_the_png_it_painted` suite) and are left as written; 262 is the one that landed. **Still open:** `drawImage` of an `<img>` needs the layout pass to have decoded it, so a page that draws before layout gets a `TypeError` rather than an on-demand fetch; `createImageBitmap`'s crop/resize options and an `<img>`-to-`ImageBitmap` path; and `OffscreenCanvas` transfer. | `src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomWindowBindings.cpp`, `src/layout/LayoutTree.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/dom/Element.hpp`, `include/litebird/js/ImageBitmap.hpp`, `tests/suites/237-the-canvas-that-drew-a-cross-origin-image.cpp`, `tests/suites/262-canvas-to-blob.cpp` | `docs/phases/144-the-canvas-hands-back-its-png.md`, [Phase 237](docs/phases/237-the-canvas-that-drew-a-cross-origin-image.md), [finding 241](docs/findings/241-the-pixels-had-an-origin-and-nobody-asked.md), [Phase 262](docs/phases/262-the-canvas-makes-its-blob.md), [finding 266](docs/findings/266-the-canvas-could-not-export-a-blob.md) | The flag is not a follow-up to `drawImage`, it is part of it: adding `drawImage` without it would have created a real cross-origin read in one commit. Any new pixel source must set the flag where it is decoded, not where it is serialized; both serializers (`toDataURL()`, `toBlob()`) must refuse the unclean bitmap |
| | | | |
| **The 2D context has `reset`, `isPointInStroke`, `createPattern` and `createConicGradient` since Phase 280** ([`docs/phases/280-the-contexts-four-missing-methods.md`](docs/phases/280-the-contexts-four-missing-methods.md), [finding 285](docs/findings/285-four-methods-the-context-did-not-have.md)): all four were **`undefined`** on the context object, where it already carried 56 other methods — so `reset()` and `createConicGradient()` threw at the call site and a hit test had no fallback. `reset()` puts every state property back, empties the path, makes the transform identity and **discards** the state stack (a `restore()` after it must not resurrect what was saved — asserted). **The trap is why the binding lives in `DomHtmlBindings.cpp`:** `to_js_value` copies `fillStyle`, `strokeStyle`, `lineWidth` and `globalCompositeOperation` onto the object as **own data properties**, and an own property shadows the live read in `JsValue::get_property`, so a `reset()` that fixed only the renderer left the object answering `#ff0000` — found by `delete g.fillStyle`. `isPointInStroke` is within half the line width of a segment, and an **open** subpath has no closing segment, which is where it deliberately differs from `isPointInPath`. `createConicGradient` is a third `CanvasGradient::Type`, sampled clockwise from `startAngle` (y grows down) over a full turn. `CanvasPattern` became a paint in Phase 370, and `setTransform` is sampled; `isPointInStroke` ignores `lineCap: round`/`square`, `lineJoin: miter` and `miterLimit`. | `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/280-canvas-2d-reset-and-patterns.cpp` | [`docs/phases/280-the-contexts-four-missing-methods.md`](docs/phases/280-the-contexts-four-missing-methods.md), [`docs/findings/285-four-methods-the-context-did-not-have.md`](docs/findings/285-four-methods-the-context-did-not-have.md); HTML §4.12.5.1 | Attack the suite, not only the code: a conic gradient with stops at 0, 0.25, 0.5 and 0.75 asserted at **all four** cardinals, because reversing the angle still answers red at east and the first three-point version passed it |
| | | | |
| **A `CanvasPattern` is a paint since Phase 370** ([`docs/phases/370-a-pattern-is-a-paint.md`](docs/phases/370-a-pattern-is-a-paint.md), [finding 370](docs/findings/370-the-pattern-painted-nothing.md)): before it, `createPattern` returned a correct object, `ctx.fillStyle === pattern` was `true`, and a 16×16 `fillRect` came out `0,0,0` — so the suite asserts **pixels**, not properties. `fillStyle`/`strokeStyle` now take three shapes (colour, `CanvasGradient`, `CanvasPattern`), each clearing the other two; the pattern is a fourth payload on `JsValue`, and it is sampled in **three** rasteriser places (`fillRect`'s fast path, `rasterize_paths`, `stroke_paths`). A pattern's tile is placed in **device space** — the inverse CTM is for gradients, which are user-space; applying it to a pattern moves the tile with the canvas. **Three defects the pixels found:** `no-repeat` repeated on both axes (the condition was `!= "repeat-y"`, true of `no-repeat`) and nothing could see it until the pattern painted; `restore()` did not restore a style on the object (the same own-property shadowing as Phase 280, and it **predates** this phase — a gradient after `restore()` was wrong too); and a style read back as `"[CanvasPattern]"` instead of the object that was set. The fix removes the own property when the style is not a colour. Sampling is filtered since Phase 382; the tile is still a copy taken at `createPattern` time, where §4.12.5.1 has a canvas-backed pattern see later drawing. | `src/js/JsValue.cpp`, `include/litebird/js/JsValue.hpp`, `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/370-a-pattern-is-a-paint.cpp` | [`docs/phases/370-a-pattern-is-a-paint.md`](docs/phases/370-a-pattern-is-a-paint.md), [`docs/findings/370-the-pattern-painted-nothing.md`](docs/findings/370-the-pattern-painted-nothing.md); HTML §4.12.5.1 | A test that reads a pixel must read the pixel it was asked for: `return d[0]` after computing `i` read pixel 0 in every assertion and made a correct engine look wrong. And a tile that separates `repeat` from `repeat-x` has to vary on **both** axes — a striped one cannot |
| | | | |
| **Images are sampled bilinearly since Phase 382, and the two properties that choose it exist** ([`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [finding 382](docs/findings/382-no-smoothing-anywhere.md)): `imageSmoothingEnabled` and `imageSmoothingQuality` were **`undefined`** on the context, and every sample this engine took was the nearest pixel — `drawImage` of a 2×2 to 8×8 came out in 8-pixel blocks. Both are **live accessors** registered in `to_js_value`, beside `globalAlpha`/`lineCap`, deliberately not copied onto the object: `fillStyle` and three others *are* copied, and Phases 280 and 370 each had to repair state that copy had shadowed. The enabled flag coerces (`0`/`""` turn it off) and starts `true`; the quality is an **enumeration** — a fourth value is ignored, not stored — and starts `"low"`. Both are carried by `save()`/`restore()` and put back by `reset()`. **An image at 1:1 must come out exactly, either way** (the half-pixel placement makes the weights `1,0,0,0`), which is what a filter that always blurs fails. **A pattern is the harder case and it broke Phase 370:** a pattern has no destination rectangle, so the CTM scale must be passed in at the call site — without that, smoothing on by default blended a 1:1 tile edge (`128,128,0` for `0,255,0`) and the four repetition rules stopped holding. **Phase 626** (finding 626) makes the quality select a filter: `low` is bilinear, `medium` and `high` box-filter a downscale (the area average of the footprint, so a fine checkerboard greys out instead of aliasing), and `high` bicubic-filters an upscale; a 1:1 draw is exact under all three. **Still open:** the general (transformed) `drawImage` path and the pattern sampler still filter bilinearly at every quality, and a sheared pattern's scale is the longer axis of the CTM inverse. | `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `tests/suites/382-image-smoothing.cpp`, `tests/suites/626-image-smoothing-quality-selects-a-filter.cpp` | [`docs/phases/382-image-smoothing.md`](docs/phases/382-image-smoothing.md), [`docs/findings/382-no-smoothing-anywhere.md`](docs/findings/382-no-smoothing-anywhere.md); Phase 626: [`docs/phases/626-image-smoothing-quality-selects-a-filter.md`](docs/phases/626-image-smoothing-quality-selects-a-filter.md), [finding 626](docs/findings/626-the-quality-that-selected-nothing.md); HTML §4.12.5.1 | Assert **both settings**: a filter that ignores the switch passes the scaled draw and fails 1:1, a switch that does nothing passes 1:1 and fails the scaled one. And hand-written pixel expectations in this area have been wrong twice where the engine was right — count the block size before asserting it. Phase 626 adds a suite for the quality selecting a filter (a 9x9 checkerboard to 3x3: `low` aliased to single cells, `medium`/`high` the box mean; 1:1 exact at all three; an upscale differing between `low` and `high`): `make test` 647/647 |
| | | | |
| **Canvas `filter` exists since Phase 406** ([`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [finding 406](docs/findings/406-no-way-to-ask-for-a-filter.md)): `typeof ctx.filter` was **`undefined`**, so none of §4.12.5.1's ten filter functions could be asked for — while `ImageFilter` had six of them implemented in `src/render/ImageFilter.cpp` and nothing reaching it. One live accessor starting at `"none"`, a **whole-value** parser (an unknown function, a bad number, an unbalanced parenthesis or a `blur()` with no unit all leave the **previous** filter in place), the two missing matrices (`hue-rotate`, `saturate`) on one shared `apply_color_matrix`, and filtering done on the **captured buffer** rather than per pixel — a filter is a property of the drawing, not of a pixel, and `blur`/`drop-shadow` need their neighbours. **`replay_captured`'s coverage gate is right for a shadow and wrong for a filter:** a blur's softened edge and a drop shadow's silhouette are all at zero coverage, so the gate silently drew an *unfiltered* shape and every "is the shape the filtered colour" assertion passed. **`blur(2)` is invalid CSS** (`<length>` needs a unit; `blur(2px)` parses), and `drop-shadow`'s colour may come first or last with the blur optional. **Phase 535** replaces the box approximation in `ImageFilter::blur` with a normalized separable Gaussian (CSS length as σ, premultiplied alpha, transparent beyond the bitmap); filter `drop-shadow()` shares it. The 3σ support and σ cap at the largest bitmap dimension bound the work. **Phase 571** gives the value an environment, taken when the setter runs: the canvas element's computed `color` and font sizes through its document's stylesheets, falling back to the initial black and 16px when the element is not connected or there is no element. Drop-shadow's unstated colour is that `currentcolor` — the CSSWG's resolution of issue 2766, which §4.12.5.1.1 maps to the element colour at the time the colour is specified — and so is the `currentcolor` keyword itself; the colour is read by the full CSS `<color>` grammar via `Color::try_parse` (`rebeccapurple`, `hsl()`, `rgba()`, `transparent`, colour-first order), and `FilterFunction::color_is_currentcolor` records the resolution while save/restore carries the colour that went in. Lengths take `em`/`ex` against the element's font size, `rem` against the root's, and the absolute units `pt`/`pc`/`in`/`cm`/`mm`/`q`; percentages still have nothing to resolve against and stay invalid. **Still open:** `url()` filters — an SVG `<filter>` reference needs the document's filter elements and is refused. The Phase 406 50px radius cap was widened to the largest bitmap dimension, which remains the σ cap. | `src/render/Canvas2D.cpp`, `src/render/ImageFilter.cpp`, `tests/suites/406-canvas-filter.cpp`, `tests/suites/535-canvas-filter-gaussian-blur.cpp`, `tests/suites/571-the-shadow-colour-is-the-element-colour.cpp`, `tests/suites/571-currentcolor-is-the-colour-at-set-time.cpp`, `tests/suites/571-filter-lengths-take-em-ex-rem-pt.cpp`, `tests/suites/571-drop-shadow-reads-the-css-color-grammar.cpp`, `tests/suites/571-filter-ignores-what-it-still-cannot-parse.cpp`, `tests/suites/571-filter-colour-survives-save-and-restore.cpp` | [`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [`docs/findings/406-no-way-to-ask-for-a-filter.md`](docs/findings/406-no-way-to-ask-for-a-filter.md), [`docs/phases/535-canvas-filter-gaussian-blur.md`](docs/phases/535-canvas-filter-gaussian-blur.md), [`docs/findings/535-box-blur-was-not-gaussian.md`](docs/findings/535-box-blur-was-not-gaussian.md); HTML §4.12.5.1 | `fast_opaque` is gated on `m_capture_depth == 0`, so a filter bypasses it for free — but suite **391** aborts on that injection before this suite runs, so prove a fast-path catch by asking the canvas, not by the runner's exit status. `grayscale(0.5)` leaves the channels **unequal** (`155,27,27`, not `154,154,154`); the sigma=1 impulse in suite 535 is held to α 41 at centre, 25 axial and 15 diagonal; that suite also holds `drop_shadow` to the Gaussian weights without changing its source, and the 10×8 source in suite 406 answers 239 at its interior pixel under sigma=2 |
| | | | |
| **Canvas text styles exist since Phase 417** ([`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [finding 417](docs/findings/417-the-spacing-nobody-could-ask-for.md)): seven of §4.12.5.1's nine `CanvasTextDrawingStyles` attributes were **`undefined`** — `letterSpacing`, `wordSpacing`, `direction`, `fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering` — so `ctx.letterSpacing = '5px'` was an ordinary **expando**: no throw, no picture, and `measureText('ab')` unchanged at 12.4755859375. Seven live accessors; a CSS `<length>` parser (`px`/`em`/`ex`/`rem`, a bare number only for zero, `5`/`5%`/`5pt`/`calc()`/`inherit` rejected and the old value kept); `apply_text_spacing`, in `layout_text` so the measurer and the painter **cannot** disagree — spacing follows every character but the first, the space goes after the last glyph of a cluster, and a `U+0020` takes the word spacing too. `direction` chooses what `start`/`end` mean (`inherit` walks the element's ancestors for `dir`, wired by `set_owner_element`), and `fontKerning: "none"` reaches the shaper (`AV` at 40px: 55.78 → 57.77). **The near-regression:** the shaper's `visual_rtl` defaults to `true` and orders Hebrew/Arabic runs already — routing `direction` into it turns that **off** for every page that never set `direction`, which is all of them; written, measured (the Hebrew box moved 20px) and reverted. **Still open:** `fontStretch`/`fontVariantCaps` are stored and select no face; `textRendering` does nothing; `ex` is half an em, not `sxHeight`; a ligature takes one spacing, not one per character. | `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/417-canvas-text-properties.cpp` | [`docs/phases/417-canvas-text-properties.md`](docs/phases/417-canvas-text-properties.md), [`docs/findings/417-the-spacing-nobody-could-ask-for.md`](docs/findings/417-the-spacing-nobody-could-ask-for.md); HTML §4.12.5.1.5 | A spacing after the **last** character widens the advance and not the ink, so `"ab"` at 6px paints the same box — use three characters to prove the painter sees it. Ink width is not advance width: a run moved by half a pixel rasterises to a box one pixel different, so assert `measureText` for a width. And a bite proof that does not fail may be the **injection's** fault: `max_width` is passed by the painter and the measurer both |
| | | | |
| **`Path2D` exists since Phase 426** ([`docs/phases/426-path2d.md`](docs/phases/426-path2d.md), [finding 426](docs/findings/426-there-was-no-path-to-reuse.md)): `typeof Path2D` was **`undefined`** — an entire interface of §4.12.5.1.7 missing while **every** context path method existed, so every shape was drawable and no path could be held. The quiet failure was on the other side: `fill` read `args[0]` as the fill rule, so **`ctx.fill({})` did not throw and filled the current path** — an ignored argument is worse than one that throws. `Path2D` **records the calls** (`Path2D::Op` in user space) and `replay_into` runs them through the context's own methods under the CTM in force: reusing `m_paths` would have been three lines and wrong, because it holds **device-space** points, so a 10×10 box under `scale(2)` would draw 10×10 and every "did it fill" assertion would still pass. `fill`/`stroke`/`clip`/`isPointInPath` dispatch on the first argument's **type** (the IDL union) and none of them disturbs the current path. `new Path2D(svgData)` reuses `build_svg_path` in `SvgRenderer.cpp` through a recording sink, so a `Path2D` and an `<svg><path>` cannot disagree. **Phase 443 closes** the four-radius `roundRect` loss (the sequence actually became `NaN`, not an average). **Phase 499 closes worker reachability** ([`docs/phases/499-path2d-in-offscreen-workers.md`](docs/phases/499-path2d-in-offscreen-workers.md), [finding 499](docs/findings/499-the-context-was-ready-before-the-global.md)): the OffscreenCanvas context already used the full `CanvasRenderingContext2D::to_js_value`; worker interpreters lacked both `OffscreenCanvas` and `Path2D`. They now expose both as bare globals and on the engine's separately modelled `self`. The first real pixel read also found that `ImageData` looked for `Uint8ClampedArray` only through `realm.window`; workers have no Window, so non-document interpreters record their `global_scope` and ImageData's built-in lookups fall back there without mislabelling the worker as a Window. Classic and module workers prove fill, stroke, clip, hit-testing, SVG data, copying, and pixels. **Phase 533 closes the promised Blob route** ([`docs/phases/533-offscreen-convert-to-blob-in-workers.md`](docs/phases/533-offscreen-convert-to-blob-in-workers.md), [finding 533](docs/findings/533-the-promise-was-behind-a-window.md)): `convertToBlob()` still fetched `Promise` only through `realm.window`, so both successful conversion and every error path returned `undefined` in a worker. It now uses the same realm-global binding as ImageData. Classic and module workers require a realm-branded Promise, an `image/png` Blob, its exact PNG signature and 3×2 IHDR dimensions through `arrayBuffer()`, plus `EncodingError` and `IndexSizeError` rejections. **Phase 545 closes ImageData construction in workers** ([`docs/phases/545-image-data-constructor-in-workers.md`](docs/phases/545-image-data-constructor-in-workers.md), [finding 545](docs/findings/545-the-interface-existed-behind-the-worker-global.md)): the interface, overloads, and worker-safe typed-array lookup already existed, but non-document interpreters did not install the constructor. The worker realm's existing constructor is now a bare global and the identical `self.ImageData`; classic and module workers construct both overloads, pass four exact RGBA pixels through OffscreenCanvas, and receive branded ImageData and typed arrays back. **Still open:** no cached Path2D flattening; OffscreenCanvas encodes PNG only. | `include/litebird/render/Path2D.hpp`, `src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `src/js/JsInterpreter.cpp`, `src/js/Worker.cpp`, `src/render/SvgRenderer.cpp`, `include/litebird/js/JsValue.hpp`, `tests/suites/426-path2d.cpp`, `tests/suites/499-path2d-in-offscreen-worker.cpp`, `tests/suites/533-offscreen-convert-to-blob-in-workers.cpp`, `tests/suites/545-image-data-constructor-in-workers.cpp` | [`docs/phases/426-path2d.md`](docs/phases/426-path2d.md), [`docs/findings/426-there-was-no-path-to-reuse.md`](docs/findings/426-there-was-no-path-to-reuse.md), [`docs/phases/499-path2d-in-offscreen-workers.md`](docs/phases/499-path2d-in-offscreen-workers.md), [`docs/findings/499-the-context-was-ready-before-the-global.md`](docs/findings/499-the-context-was-ready-before-the-global.md), [`docs/phases/533-offscreen-convert-to-blob-in-workers.md`](docs/phases/533-offscreen-convert-to-blob-in-workers.md), [`docs/findings/533-the-promise-was-behind-a-window.md`](docs/findings/533-the-promise-was-behind-a-window.md), [`docs/phases/545-image-data-constructor-in-workers.md`](docs/phases/545-image-data-constructor-in-workers.md), [`docs/findings/545-the-interface-existed-behind-the-worker-global.md`](docs/findings/545-the-interface-existed-behind-the-worker-global.md); HTML §4.12.5.1.7 | A `Path2D` must be in **user space**: assert that a 10×10 path under `scale(2)` covers 20×20, or the device-space implementation passes everything. `fill(path)` must leave the current path alone — probe it by filling the current path **after** it, which is how the `m_paths.clear()` bug showed. And `build_svg_path` sits in an anonymous namespace that closes at end of file, so a helper defined below it still will not link: check `nm` when a symbol "exists" but does not |
| | | | |
| **A `Path2D` preserves all four `roundRect` radii since Phase 443** ([`docs/phases/443-four-radii-through-a-path.md`](docs/phases/443-four-radii-through-a-path.md), [finding 443](docs/findings/443-the-sequence-became-nan.md)): Phase 426 recorded one radius, so `p.roundRect(5,5,40,40,[15,0,0,0])` converted the sequence itself with `ToNumber`; it became `NaN`, was clamped to zero, and drew four square corners while the context's direct method rounded **only top-left**. Both pictures looked plausible and nothing threw. The documented reason said the context took only one radius; it already had a complete four-radius overload, including proportional scaling when adjacent corners do not fit. `Path2D::Op` now has a `RoundRectRadii` kind with four values in top-left, top-right, bottom-right, bottom-left order, and replay calls that existing overload — no second geometry. The recorder resolves the 1/2/3/4-value spreading rule, keeps bare/equal radii on the one-value kind, and records an empty sequence as `Rect` to match the direct binding. A broad direct-vs-path probe found elliptical `[x,y]` pairs are converted to zero by the direct binding; this phase matches that shared limitation instead of improving one route alone. **Bite proof:** restoring Phase 426's exact recorder fails Part 1, dropping `[]` fails Part 4, swapping top-right/bottom-left fails Part 2. **Closed by later phases:** Phase 454 added shared elliptical radii; Phase 466 made an explicit empty sequence a `RangeError`. **Still open:** no flattened-path cache. | `include/litebird/render/Path2D.hpp`, `src/js/DomHtmlBindings.cpp`, `src/render/Canvas2D.cpp`, `tests/suites/443-path2d-roundrect-radii.cpp` | [`docs/phases/443-four-radii-through-a-path.md`](docs/phases/443-four-radii-through-a-path.md), [`docs/findings/443-the-sequence-became-nan.md`](docs/findings/443-the-sequence-became-nan.md); HTML §4.12.5.1 | When two exposed forms promise the same shape, use one as a **relational oracle** for the other before writing geometry. Here direct `roundRect` already had the complete answer. Compare all pixels, not only the centre or bounding box: losing the radii preserves both and a square rectangle looks reasonable. And probe the whole argument grammar — the first four-number fix still drew nothing for `[]` and disagreed on `[x,y]` pairs. |
| | | | |
| **`roundRect` preserves elliptical corner radii since Phase 454** ([`docs/phases/454-roundrect-elliptical-radii.md`](docs/phases/454-roundrect-elliptical-radii.md), [finding 454](docs/findings/454-the-pair-became-no-radius.md)): after Phase 443 kept four circular radii, both direct and `Path2D` routes still converted `{x:20,y:5}` (and the engine's inner-array spelling `[20,5]`) to one number, got `NaN`, clamped it to zero and drew a square corner. Comparing direct with `Path2D` could not find it because both were identically wrong; the independent oracle is a hand-built path using the already-correct `ellipse()`. The shared `round_rect` geometry now takes four `Point`s (`x` horizontal, `y` vertical), scalar overloads end there with equal axes, `Path2D::Op` records all eight values, and the four corners are four lines plus four calls to `ellipse` — no second curve approximation. Overlap uses one common minimum factor, horizontal sums against width and vertical sums against height, preserving each ellipse's aspect ratio. Both bindings accept DOMPointInit objects and the existing nested-array points, and spread the complete pair through 1/2/3/4-value sequences. A zero axis makes the whole corner square, avoiding a diagonal where a degenerate ellipse was skipped. **Bite proof:** point→zero and y→x fail Part 1's manual ellipse; vertical overlap using x fails Part 5's tall case; dropping y only at replay fails Phase 443's relational assertion. **Closed by later phases:** Phase 466 rejects negative components and sequences outside 1..4 with `RangeError`; Phase 475 swaps corner identities when dimensions flip. **Still open:** no other limitation from this radius-geometry task is known. | `include/litebird/render/Canvas2D.hpp`, `include/litebird/render/Path2D.hpp`, `src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/454-roundrect-elliptical-radii.cpp` | [`docs/phases/454-roundrect-elliptical-radii.md`](docs/phases/454-roundrect-elliptical-radii.md), [`docs/findings/454-the-pair-became-no-radius.md`](docs/findings/454-the-pair-became-no-radius.md); HTML §4.12.5.1 | A relational oracle is no longer independent when both sides join above the defect. Direct and recorded `roundRect` both drew the same square; the manual `ellipse()` path joins below the lost x/y representation. Test both orientations: the wrong overlap calculation passed 15×5 and failed only 5×15. |
| | | | |
| **`roundRect` rejects invalid radius lists before changing a path since Phase 466** ([`docs/phases/466-roundrect-validates-radii.md`](docs/phases/466-roundrect-validates-radii.md), [finding 466](docs/findings/466-an-invalid-corner-still-drew.md)): negative scalar/DOMPoint components, `[]`, and `[1,2,3,4,5]` all returned normally on both direct and `Path2D` routes. Geometry's defensive clamp made negatives square, empty fell through to `rect`, and a fifth value vanished. Both bindings now throw **`RangeError`** for a negative component or a sequence outside 1..4, before direct geometry or `Path2D::add_op`; omitted radii and `-0` remain valid. The state boundary is the point: a mutation that called geometry and threw afterwards passed every exception assertion and failed Part 5 because the rejected box still painted. The suite protects direct `m_paths` and the recorded operation list separately, and updates only Phases 443/454's deliberate empty-list fallback assertions. **Bite proof:** accepting negatives and throwing `TypeError` fail Part 1; late validation fails Part 5's forbidden pixel; truncating a fifth `Path2D` entry fails Part 4. **Closed in Phase 475** ([phase](docs/phases/475-roundrect-negative-dimensions-flip-corners.md), [finding](docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md)): when width is negative, the shared geometry swaps TL↔TR and BL↔BR; when height is negative, it swaps TL↔BL and TR↔BR. Both flips compose, and the direct-context and `Path2D` routes are checked against positive normalized controls. No remaining `roundRect` corner-identity issue is known. | `src/render/Canvas2D.cpp`, `src/js/DomHtmlBindings.cpp`, `tests/suites/466-roundrect-invalid-radii.cpp`, `tests/suites/443-path2d-roundrect-radii.cpp`, `tests/suites/454-roundrect-elliptical-radii.cpp`, `tests/suites/475-roundrect-negative-dimensions-flip-corners.cpp` | [`docs/phases/466-roundrect-validates-radii.md`](docs/phases/466-roundrect-validates-radii.md), [`docs/findings/466-an-invalid-corner-still-drew.md`](docs/findings/466-an-invalid-corner-still-drew.md); Phase 475: [`docs/phases/475-roundrect-negative-dimensions-flip-corners.md`](docs/phases/475-roundrect-negative-dimensions-flip-corners.md), [`docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md`](docs/findings/475-roundrect-kept-radii-on-the-wrong-corners.md); HTML §4.12.5.1 | A clamp is not API validation, and “it threw” does not prove “it did not happen.” Catch the exception, then inspect the state the rejected mutator would have changed. Omitted radii and explicit `[]` are different inputs; test `-0` so `< 0` does not become `<= 0`. |
| | | | |
| **Canvas shadows exist since Phase 391** ([`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [finding 391](docs/findings/391-nothing-cast-a-shadow.md)): `shadowBlur`, `shadowColor`, `shadowOffsetX`, `shadowOffsetY` were all **`undefined`**, so nothing this engine drew ever cast one. Four live accessors and a `ShadowCapture` guard now paint a primitive's shadow underneath the shape; `shadowColor` starts transparent black, and the offsets move it to `(x + ox, y + oy)`. **Phase 557** ([phase](docs/phases/557-canvas-shadow-blur-gaussian.md), [finding](docs/findings/557-shadow-blur-was-a-box.md)) replaces the three box passes and rounded radius with `ImageFilter::blur_alpha`, using the shared normalized Gaussian kernel at **sigma = `shadowBlur / 2`**. Fractional sigma is retained, the kernel is truncated at three standard deviations with transparent pixels outside the canvas, and zero blur remains sharp. The `shadowBlur` state stays a double until the kernel bounds its work to the canvas. **Oracle:** `tests/suites/557-canvas-shadow-blur-gaussian.cpp` checks a one-pixel shadow impulse: blur 2 (σ=1) gives alpha 41 centre / 25 axial / 15 diagonal / 5 two pixels out; blur 1 (σ=0.5) gives 158 / 21 / 3. `make -j2 test`: 593 engine suites and 114 cross-origin checks passed. **Phase 614** ([notes](docs/phases/614-canvas-shadow-alpha.md), [finding 614](docs/findings/614-shadows-ignored-paint-alpha.md)) fixes shadow source alpha, double global alpha, filter source alpha, and zero-offset self-shadow; it tests gradient-filled text, `putImageData`, and OffscreenCanvas. **Phase 620** ([notes](docs/phases/620-clip-shadows-after-drawing.md), [finding 620](docs/findings/620-shadow-source-was-clipped-too-soon.md)) defers the clip until captured shadows, filters, and source pixels are replayed, avoiding double clip coverage and allowing shadows from outside a clip to land inside. **Still open:** capture and blur buffers are canvas-sized, not bounding-box-sized; shapes outside the canvas cannot cast an offset shadow back inside; the seven text properties (`letterSpacing`, `wordSpacing`, `direction`, `fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering`) are still `undefined`. | `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/render/ImageFilter.hpp`, `src/render/ImageFilter.cpp`, `tests/suites/391-canvas-shadows.cpp`, `tests/suites/557-canvas-shadow-blur-gaussian.cpp` | [`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [`docs/findings/391-nothing-cast-a-shadow.md`](docs/findings/391-nothing-cast-a-shadow.md); Phase 557: [`docs/phases/557-canvas-shadow-blur-gaussian.md`](docs/phases/557-canvas-shadow-blur-gaussian.md), [`docs/findings/557-shadow-blur-was-a-box.md`](docs/findings/557-shadow-blur-was-a-box.md); HTML §4.12.5.1 | The box-kernel defect is held by impulse pixels, not a visual-ramp-only assertion: shadowBlur 2 must use σ=1, while shadowBlur 1 must preserve σ=0.5 rather than round to a one-pixel box. Keep the original-context default-colour assertion; copying `shadowColor` to a fresh context lets an opaque default pass. `reset()` resets drawing state, not the bitmap. |
| | | | |
| **AVIF, still: an AV1 intra-frame decoder.** The container is read since Phase 172 ([`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), finding 172): `AvifContainer` parses `ftyp`, `pitm`, `iloc`, `iinf`/`infe`, `iprp`/`ipco`/`ipma`, `ispe`, `pixi`, `av1C` and `colr`, bounds-checks every length and offset against its parent, and hands back the primary `av01` item's bytes, its size, its bit depths and its decoder configuration. 200,000 mutated files through it under ASan and UBSan: no crash. **Phase 218** ([`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md)) adds the CI-enforced differential oracle `make verify-avif` (`tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json`, `media_check --probe-avif`/`--decode-avif`/`--fuzz-batch avif`, also wired into `asan-verify`) with an independent ISO-BMFF + AV1 §5.3 OBU parser, 6 committed libheif-verified AVIF fixtures + 3 live libheif patterns, 8 hostile/malformed/unsupported refusals, 200 deterministic fuzz mutations, 5 negative controls, and an end-to-end `<img src="data:image/avif;base64,...">` `known_failure` reftest in `tests/render/reftests.json` — grading any future AV1 decoder pixel-by-pixel against libheif RGBA (`KNOWN` -> `FIXED` gate). What is still missing is the picture: there is no AV1 decoder, so `ImageDecoder::decode` returns `nullptr` for an AVIF and both the unit test and `verify-avif` / `reftests.json` assert that on purpose, so the day one lands they flip and say the row is done. AV1 is not VP8: `Vp8Decoder.cpp` is 1,451 lines and 583 of tables for a much smaller codec, so this is several sessions, not one. The AV1 specification's own §9.4 lists the default CDF tables normatively, which is where `Vp8Tables.cpp` took VP8's from RFC 6386 — take them from there, not from libaom. Alpha is a second `av01` item marked by an `auxl` reference (`iref`/`auxC`, not read here); a tiled image's primary is a `grid` item (refused, `Unsupported`); a sequence (`avis`) keeps frames in a track, not in `meta`; `irot`, `imir` and `clap` change presentation and are not read | `src/render/AvifContainer.cpp`, `include/litebird/render/AvifContainer.hpp`, `src/render/ImageDecoder.cpp`, `tools/media_check.cpp`, `tools/conformance/verify_avif.py`, `tests/media/avif/corpus.json` | [`docs/phases/172-the-avif-container-read-and-the-picture-still-open.md`](docs/phases/172-the-avif-container-read-and-the-picture-still-open.md), section 4; [`docs/findings/172-the-box-was-read-as-a-picture.md`](docs/findings/172-the-box-was-read-as-a-picture.md); [`docs/phases/218-avif-picture-and-container-oracle.md`](docs/phases/218-avif-picture-and-container-oracle.md), [finding 222](docs/findings/222-avif-picture-decoding-unmeasured.md); the AV1 specification §9.4 (default CDF tables), ISO/IEC 14496-12 (the box structure), ISO/IEC 23000-22 and the AV1 Image File Format specification | The row used to be one word, which read as one task and is several. The oracle (`make verify-avif`) is now in CI and ready to grade any AV1 intra-frame decoder pixel-by-pixel against libheif | `src/render/AvifContainer.cpp` (`Walk`) |
| | | | |
| **Audio/Video (`HTMLMediaElement`, `MediaSource`, Web Audio), WebCodecs, and WebGL 1/2 — measured by CI oracle since Phase 229** ([`docs/phases/229-media-webgl-and-codecs-oracle.md`](docs/phases/229-media-webgl-and-codecs-oracle.md), [finding 233](docs/findings/233-audio-video-webgl-and-codecs-unmeasured.md)). `make verify-media-webgl-codecs` (`tools/conformance/verify_media_webgl_codecs.py`, `tests/conformance/media_webgl_codecs.json`, wired into CI `Build & unit tests` and `asan-verify`) grades **25 normative spec checks** with **5 built-in negative controls** under the `PASS`/`KNOWN`/`FIXED`/`FAIL` contract: **25/25 pass, 0 `KNOWN`** (**`audio_video=12/12`**, **`webcodecs=5/5`**, **`webgl=8/8`**). Phase 253 ([finding 257](docs/findings/257-a-media-element-kept-nothing.md), [phase](docs/phases/253-an-honest-media-element.md)) promoted 6 `HTMLMediaElement` state/constant/range-error/`canPlayType`/`play()` cases; Phase 275 ([finding 279](docs/findings/279-webgl-contexts-and-rasterizer-were-missing.md), [phase](docs/phases/275-webgl-software-pipeline.md)) landed the CPU software WebGL 1.0/2.0 pipeline + GLSL ES 1.00/3.00 compiler/evaluator and cleared all 6 WebGL cases plus `webgl_clear_paints_canvas_green` (**65/66** in `tests/render/reftests.json`); **Phase 287** ([finding 292](docs/findings/292-media-decode-mse-web-audio-and-webcodecs-were-missing.md), [phase](docs/phases/287-media-audio-mse-and-webcodecs.md)) added the RIFF/WAVE PCM/IEEE-float decoder, `HTMLMediaElement` `data:` WAV loading (`readyState`, `duration`, `buffered`/`seekable` `TimeRanges`, `MediaError`, `play()`), W3C MSE (`MediaSource`, `SourceBuffer`, `SourceBufferList`), W3C Web Audio (`BaseAudioContext`, `AudioContext`, `OfflineAudioContext` DSP renderer, `AudioBuffer`, `decodeAudioData`, `GainNode`, `OscillatorNode`, `AudioBufferSourceNode`, `AnalyserNode`, `BiquadFilterNode`), and W3C WebCodecs (`VideoFrame`, `AudioData`, `EncodedVideoChunk`, `EncodedAudioChunk`, `VideoDecoder`/`VideoEncoder`/`AudioDecoder`/`AudioEncoder`, VP8 keyframe bridge), clearing the final 7 `KNOWN` cases. Still open beyond the 25-case oracle: streaming container demuxers (MP4/WebM/Ogg/MP3), compressed audio/video codecs (H.264/VP9/AV1/Opus/AAC/Vorbis), and hardware audio playback. | `include/litebird/render/MediaAudioCodecs.hpp`, `src/render/MediaAudioCodecs.cpp`, `include/litebird/render/WebGL.hpp`, `src/render/WebGL.cpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomMediaBindings.cpp`, `tools/conformance/verify_media_webgl_codecs.py`, `tests/conformance/media_webgl_codecs.json`, `tests/suites/253-html-media-element-state.cpp`, `tests/suites/275-webgl-software-pipeline.cpp`, `tests/suites/287-media-audio-mse-and-webcodecs.cpp`, `tests/render/reftests.json` | [`docs/phases/229-media-webgl-and-codecs-oracle.md`](docs/phases/229-media-webgl-and-codecs-oracle.md), [finding 233](docs/findings/233-audio-video-webgl-and-codecs-unmeasured.md); [`docs/phases/253-an-honest-media-element.md`](docs/phases/253-an-honest-media-element.md), [finding 257](docs/findings/257-a-media-element-kept-nothing.md); [`docs/phases/275-webgl-software-pipeline.md`](docs/phases/275-webgl-software-pipeline.md), [finding 279](docs/findings/279-webgl-contexts-and-rasterizer-were-missing.md); [`docs/phases/287-media-audio-mse-and-webcodecs.md`](docs/phases/287-media-audio-mse-and-webcodecs.md), [finding 292](docs/findings/292-media-decode-mse-web-audio-and-webcodecs-were-missing.md); WHATWG HTML §4.8.11 & §4.12.5, W3C MSE, W3C Web Audio, W3C WebCodecs, Khronos WebGL 1.0/2.0 | **25/25 PASS (0 `KNOWN`) across `audio_video`, `webcodecs`, and `webgl` as of Phase 287** (plus `webgl_clear_paints_canvas_green` in `reftests.json`). Next: compressed container/codec demux & decode (MP4/WebM/Opus/AAC/H.264/VP9/AV1) |
| | | | |
| **The tree-walker's per-iteration cost is measured since Phase 204** (`docs/phases/204-the-tree-walker-pays-for-names-it-already-found.md`, finding 208): `make bench-js-core` (`tools/bench/bench_js_core.py`) runs seven scripts: a top-level global-var loop plus six local cases — a loop, a property loop, a call, recursion, an array and a method call. The local cases run **inside a function** (a top-level `var` is a property of `window` here, and measured 748 ms against 355 ms for the same loop in Phase 204), while the global case measures that path directly; **Node.js runs the global case with `-e`** so the `var` is global rather than CommonJS-local. Builds are alternated and medians reported, because every number on a two-vCPU host moves ±20% run to run. On `3a0b600`'s engine the tree-walker is **3× V8 on recursion and array indexing, 9× on a loop, 18× on a property loop and 27.5× on a call** — so `ROADMAP.md`'s "50–100× on loops and calls" was right about calls and wrong about loops, and that row now says this. Phase 204 took the counter: `eval_update` walks the scope chain **once** for `i++` and writes the binding it found, where it used to build a `Reference` (a `std::string` and a `JsValue` copy) and walk twice — **`loop` 1.11–1.13×, `property` 1.07–1.09×, `array` 1.01–1.10×, and `call`/`method`/`recursion` unchanged.** A per-scope cache of the last four bindings looked up was also built, proved correct, measured at **1.04×/1.00×/1.13× for 176 bytes of every scope, and reverted**; so was a global version stamp (bumped 3,000,078 times in a 1M-iteration loop, because a call defines three or four bindings) and a cached stack floor. **The scope chain is not where a loop's time goes in this engine** — the copies around a `Reference` were. **Phase 425 (PR #425, finding 425) corrected and optimized the next item:** a script-level `var` is an own global-object property here, not a scope binding followed by a second store. Before the fast path, `assign_identifier` missed `env->try_assign`, then `set_property` made `WindowExotic::set` and `assign_hook` repeat the failed binding lookup before one property store. Assignment now stores a writable own data property directly only when the global object is unfrozen; `eval_update` does likewise only for writable data properties with primitive values on an unfrozen global (object coercion can run user code). Accessors, read-only properties, frozen globals, `with`, and unresolved names stay on the general path. The 1.5M top-level loop moved **821.2 → 424.0 ms (1.94× faster)** vs the pre-change binary and **9.8× Node**; six local cases ranged **0.96–1.07×**, within the host's ±20% run noise. **Phase 455 (PR #455, finding 455) measured and optimized a narrow part of this frame cost:** for simple parameters without parameter expressions, `invoke_function` reserves a bounded estimate of 2–16 environment bindings before defining `this`, parameters, `var` names and hoisted functions. Two 31-run batches moved the `call` case **650.3 → 609.7 ms (1.07×)** and **644.1 → 604.8 ms (1.06×)**; Node measured 28.8 ms and 25.9 ms (21.2× and 23.4×). Its suite covers parameters, duplicate parameters, hoisted functions, `var` redeclaration, `arguments`, closures, defaults and arrows. **Still open:** `invoke_function` still allocates a `shared_ptr` environment, calls `define` for each binding, and constructs its `prepare` lambda and `EnvScope`; the Phase 204 profile's ~2.4 µs call-frame cost is not eliminated by this reserve; `JsValue::set_property`'s exotic branch compares origins through a `std::function` per write; `js_check_stack` recomputes the thread's stack floor per expression (~2% of the profile, caching it unproven); a `Binding` is 80 bytes, 32 of them an uninterned name | `src/js/JsEval.cpp`, `include/litebird/js/JsInterpreter.hpp`, `tools/bench/bench_js_core.py`, `Makefile`, `AGENTS.md`, `tests/suites/425-global-var-fast-path.cpp`, `tests/suites/455-function-call-environment-reserve.cpp` | `docs/phases/204-the-tree-walker-pays-for-names-it-already-found.md`, `docs/findings/208-the-evaluator-refound-the-name.md`, `docs/phases/425-global-var-fast-path.md`, `docs/findings/425-global-var-fast-path.md`, `docs/phases/455-function-call-frame-reserve.md`, `docs/findings/455-function-call-frame-growth.md` | The Phase 204 suite is `a_counter_is_written_where_the_walk_found_it` (postfix/prefix, a string counter, a property counter that is not the fast path, a shadow, an `eval` write — `1,2,`, as Node v22.22.3 prints — a global counter, the words of the `const`/TDZ refusals, per-iteration `let`, an undeclared name). Phase 425 adds `global_var_fast_path_preserves_global_object_semantics` (global assignments and updates, string and object coercion, accessors, read-only and frozen-global strict refusal, `with`, and local shadowing). Phase 455 adds `function_call_environment_reservation_preserves_bindings` (parameters, duplicate parameters, hoisted functions, `var` redeclaration, `arguments`, closures, defaults and arrows). The repeated call check is `python3 tools/bench/bench_js_core.py build/litebird --baseline <pre-change-binary> --only call --reps 31`; `make bench-js-core` runs all seven cases and `BENCH_JS_MAX_RATIO=` gates them. Other cases moved in both directions on this host, so Phase 455 claims only the repeated `call` result. The global-var path is fast-pathed by Phase 425; small-frame vector growth is optimized by Phase 455, while the remaining call setup and the bytecode VM are still open |
| | | | |
| **The bytecode VM has a differential oracle since Phase 259** (`docs/phases/259-the-vm-nothing-called.md`, finding 263): `ROADMAP.md` row 7 asks for the VM as the single engine with the tree-walker kept as a differential oracle, and **the oracle did not exist**. `grep -rn eval_bytecode tests/ tools/` was **empty** — no test, no tool, no caller — so the compiler was free to refuse `var` outright (`Function-scoped var is not supported by the bytecode compiler`), which it did, making **every ordinary script uncompilable**; 8 of 12 probe cases were refused and the 4 that worked had no declaration in them. A subsystem nothing calls cannot fail, so it does not. `make verify-bytecode` is new: `tools/conformance/bytecode_probe` runs one script through `eval` and `eval_bytecode` on the same document and `tools/conformance/verify_bytecode_agreement.py` requires the two answers to be equal, over **28 cases that must agree and 7 the compiler still refuses**, each named (destructuring, `switch`, `try`, `for...of`, `typeof` and the other unary operators, object spread, tagged templates). A case that starts agreeing while listed as refused **fails the run**, as the pixel oracle's `FIXED` does, so the list shrinks by decision and cannot quietly grow. It was **shown to fail** before it was trusted: with `+` compiling to `OpSubtract`, 11 disagreement lines appeared. The compiler learned `var` (**a binding of the function, not the block** — `var a = 1; { var b = 2; } a + b` is 3; a `let`-shaped stack slot answered 1, because leaving the block pops the slot), the ternary, `do`/`while`, `break` and `continue`: **28/28 agree, 395 suites**. Three defects found, all silent and two of them infinite loops: a block-nested `var` gave 1 instead of 3; `break` patched before `emit_loop` pointed *at* the back edge, so `while (true) { …; break; }` never ended; and a forward operand written at `at + 1` instead of `at` (because `emit_jump` answers the *operand* offset, not the opcode's) wrapped a jump to **65297**. **Still open:** making the VM *the engine* is much larger — it has no closures, `this`, `arguments`, exceptions or iterator protocol, which is why `require_simple_function` refuses so much; and **nothing was made faster** by this phase, which is the honest result. **Phase 273** ([`docs/phases/273-the-vm-says-what-type.md`](docs/phases/273-the-vm-says-what-type.md), [finding 277](docs/findings/277-the-vm-had-no-typeof.md)) then taught the compiler the one unary operator it refused: `typeof` compiles to `OpTypeOf`, which the VM answers with the tree-walker's own `js_typeof_value`, and an unresolvable operand answers `undefined` rather than throwing (`OpGetGlobal` pushes `undefined`). The case moved from REFUSES to AGREES — **33 agree, 6 refuse** — and `tests/suites/273-the-vm-says-what-type.cpp` holds it. **Phase 291** ([`docs/phases/291-the-vm-switches-on-a-discriminant.md`](docs/phases/291-the-vm-switches-on-a-discriminant.md), [finding 296](docs/findings/296-the-switch-went-to-an-interpreter.md)) then taught the compiler the one statement kind left on the list: `switch` compiles `ECMA-262 14.13.4` — the discriminant is evaluated once and kept on the stack, each clause test is a strict equality evaluated in source order until the first match, bodies fall through to the end, a plain `break` leaves the switch, and an unlabelled `continue` inside one reaches the enclosing loop (`Loop` gained an `is_switch` flag to tell the two apart). The clause scope is one block scope around the whole switch. The case moved from REFUSES to AGREES — **43 agree, 5 refuse** — and `tests/suites/291-the-vm-switches-on-a-discriminant.cpp` holds it. **Phase 384** ([`docs/phases/384-the-vm-spreads-an-object.md`](docs/phases/384-the-vm-spreads-an-object.md), [finding 384](docs/findings/384-the-object-literal-had-no-spread.md)) then taught the compiler the object-literal spread: the literal is built in source order on the stack — one empty object, `OpObjectDefine` for each `key: value`, `OpObjectSpread` for each spread — and the VM answers a spread with **the tree-walker's own `copy_data_properties`** (ECMA-262 §7.3.24), moved out of `JsEval.cpp`'s anonymous namespace so the VM links it; `JsOps.hpp` is #366's and was not touched. Computed keys, methods, accessors and `__proto__` remain refused, and the no-spread path is unchanged. The case moved from REFUSES to AGREES — **52 agree, 4 refuse** — and `tests/suites/384-the-vm-spreads-an-object.cpp` holds it. **Phase 397** ([`docs/phases/397-the-template-the-vm-never-called.md`](docs/phases/397-the-template-the-vm-never-called.md), [finding 397](docs/findings/397-the-template-the-vm-never-called.md)) then taught the compiler the tagged template: the tag evaluates first, the strings array is built fresh per evaluation with `raw` defined hidden (`OpDefineTemplateRaw`), the substitutions left to right, and `OpCall` carries the strings plus the substitutions — the same order `eval_tagged_template` runs. The case moved from REFUSES to AGREES — **59 agree, 3 refuse** — and `tests/suites/397-the-vm-calls-a-tagged-template.cpp` holds it. **Phase 421** ([phase](docs/phases/421-the-vm-binds-an-array.md), [finding](docs/findings/421-the-vm-refused-array-bindings.md)) compiles array binding declarations with a shared lazy iterator cursor, closes it on abrupt completion, and calls compiled iterator methods in the VM. The original refusal and 15 further cases now agree: **75 agree, 2 refuse**; `tests/suites/421-the-vm-binds-an-array.cpp` also checks iterator-close failure paths. Object patterns and destructuring assignments remain refused; `try`/`catch`, `for…of`, and general VM closure/receiver semantics remain open. **Phase 446** ([phase](docs/phases/446-the-vm-iterates-for-of.md), [finding](docs/findings/446-the-loop-the-vm-refused.md)) compiles simple `for…of` variable bindings and assignments using a lazy iterator step, closes on break/return/throw, and skips closing on a failing iterator step. The original case and 24 more move the oracle to **100 agree, 1 refuse**; `tests/suites/446-the-vm-iterates-for-of.cpp` also asserts cleanup and explicit refusals. `for…in`, `for await…of`, lexical and destructuring loop heads, and general closure semantics remain open. **Phase 456** ([phase](docs/phases/456-the-vm-catches-exceptions.md), [finding](docs/findings/456-the-try-the-vm-refused.md)) compiles ordinary try/catch with a simple or absent catch binding and unwinds frames, stack and iterators to its handler. The original last refusal and 18 witnesses agree: **119 agree, 5 refuse**; `finally`, catch patterns, jumps out of protected blocks or catch, and functions in catch remain explicit refusals. Nullish property reads originally did not throw; **Phase 474** ([phase](docs/phases/474-vm-nullish-property-reads.md), [finding](docs/findings/474-nullish-property-reads.md)) makes dotted and indexed VM reads raise a catchable `TypeError` for null or undefined. A computed key expression runs, but an object key is not coerced when its base is nullish, as Node requires. The original witness failed before the fix; 7 further cases bring the oracle to 143 agree, 8 refuse. **Phase 496** ([phase](docs/phases/496-nullish-computed-read-order.md), [finding](docs/findings/496-nullish-read-coerced-the-key.md)) fixes the tree-walker's early object-key conversion on nullish computed reads and method calls: the key expression runs first, then the base check, then conversion only for a non-nullish base. The original witness failed before the fix; three cases bring the combined oracle to **160 agree, 10 refuse**. **Phase 510** ([phase](docs/phases/510-nullish-computed-writes.md), [finding](docs/findings/510-nullish-reference-coerced-the-key.md)) removes the early object-key conversion for nullish computed assignments, updates and `delete`; simple assignment and destructuring still defer their TypeError until the value is ready. **Phase 530** ([phase](docs/phases/530-optional-delete.md), [finding](docs/findings/530-optional-delete-left-property.md)) makes optional `delete` preserve and delete its final property reference rather than read it; a short-circuited chain returns true without evaluating later keys. **Phase 586** fixes simple-assignment object-key conversion after the RHS. **Still open:** tree-walker compound/update object keys convert once instead of twice. **Phase 546** ([phase](docs/phases/546-vm-noncallable-calls.md), [finding](docs/findings/546-vm-noncallable-call-error.md)) makes `OpCall` throw a JavaScript TypeError without converting the non-callable value, after argument evaluation; eleven witnesses bring the oracle to **199 agree, 8 refuse**. **Phase 552** ([phase](docs/phases/552-vm-nullish-dotted-writes.md), [finding](docs/findings/552-vm-nullish-dotted-writes.md)) makes nullish dotted writes throw a JavaScript TypeError after the RHS and evaluates a simple dotted assignment base first; thirteen cases bring the oracle to **231 agree, 8 refuse** after Phase 540. **Phase 563** ([phase](docs/phases/563-vm-dotted-reference.md), [finding](docs/findings/563-vm-dotted-reference.md)) retains the original base for compound dotted writes and prefix/postfix updates; 22 witnesses bring the oracle to **275 agree, 8 refuse** after Phase 558. **Phase 578** ([phase](docs/phases/578-vm-update-numeric-conversion.md), [finding](docs/findings/578-vm-update-numeric-conversion.md)) converts update operands to numbers before arithmetic and before saving a postfix result; 28 witnesses bring the oracle to **340 agree, 6 refuse** after Phase 568. **Phase 588** ([phase](docs/phases/588-vm-computed-reference.md), [finding](docs/findings/588-vm-computed-reference.md)) retains the base and raw key for computed assignment/update references, preserving evaluation and per-access key conversion; 32 witnesses bring the oracle to **411 agree, 5 refuse** after Phase 582. **Phase 589** ([phase](docs/phases/589-computed-key-access.md), [finding](docs/findings/589-computed-key-access.md)) retains the tree-walker’s raw computed key through read and write, including logical assignment and computed `super`; six Phase 588 witnesses now agree, for **417 agree, 5 refuse**. **Still open:** BigInt, other VM arithmetic coercion, generic rather than source-named call diagnostics, and function-valued property reads being unconditionally bound (`e.constructor === TypeError` is false even though its prototype is correct). `tests/suites/456-the-vm-catches-exceptions.cpp` exercises nested catches and cleanup. **Phase 464** ([phase](docs/phases/464-the-vm-runs-finally.md), [finding](docs/findings/464-the-finalizer-the-vm-refused.md)) compiles finally on normal and throwing paths, preserving a pending throw unless the finalizer throws. The original finally refusal and 16 witnesses bring the oracle to **136 agree, 8 refuse**; return or jumps through finally and functions within it remain refused. `tests/suites/464-the-vm-runs-finally.cpp` checks nested finalizers, iterator cleanup and pending values. **Phase 479** ([phase](docs/phases/479-the-vm-returns-through-finally.md), [finding](docs/findings/479-the-return-that-skipped-finally.md)) compiles a return through one simple try/finally, retaining the result while the finalizer runs. The original case and 13 witnesses bring the oracle to **150 agree, 10 refuse**; nested handlers, loop/iterator unwinding, catch-and-finally and returns from a finalizer stay refused. `tests/suites/479-the-vm-returns-through-finally.cpp` checks scopes, throws and rooting; with Phase 474's seven cases the combined oracle has **157 agree, 10 refuse**. **Phase 504** ([phase](docs/phases/504-the-vm-returns-through-nested-finalizers.md), [finding](docs/findings/504-the-nested-finalizer-return.md)) unwinds returns through nested simple try/finally blocks, preserving the value and finalizer order. The original case plus 11 witnesses bring the oracle to **172 agree, 10 refuse**; intervening catch handlers, loops, switches and returns from finalizers remain refused. `tests/suites/504-the-vm-returns-through-nested-finalizers.cpp` checks scopes, throws, GC and ordering. **Phase 524** ([phase](docs/phases/524-the-vm-returns-through-catch-and-finally.md), [finding](docs/findings/524-the-return-across-catch.md)) tracks catch and finally handlers in runtime order and removes them inside out on return, preserving outer handlers for finalizer throws. Three protected-return refusals and 14 witnesses bring the oracle to **188 agree, 8 refuse**. Returns from catch through an active finalizer, returns from finalizers, and loop/iterator unwinding remain refused; `tests/suites/524-the-vm-returns-through-catch-and-finally.cpp` covers exceptions, scopes, GC and callbacks. **Phase 540** ([phase](docs/phases/540-the-vm-returns-from-catch-through-finally.md), [finding](docs/findings/540-the-catch-return-behind-finally.md)) extends that ordered unwind to returns from catch bodies. The original refusal and 18 witnesses bring the oracle to **218 agree, 8 refuse**; finalizer returns and loop/iterator unwinding remain refused. `tests/suites/540-the-vm-returns-from-catch-through-finally.cpp` checks nested scope, throw precedence, GC and callbacks. **Phase 558** ([phase](docs/phases/558-the-vm-returns-through-finalizers-and-outer-loops.md), [finding](docs/findings/558-the-finalizer-and-iterator-return.md)) handles returns when every active handler is inside all loops: finalizers run before the enclosing for-of cursors close inside out. Two refusals and 20 witnesses bring the oracle to **253 agree, 8 refuse**; interleaved handlers/loops and returns from finalizers remain refused. `tests/suites/558-the-vm-returns-through-finalizers-and-outer-loops.cpp` checks ordering, throw precedence, nested cursors, GC and callbacks. **Phase 568** ([phase](docs/phases/568-return-through-interleaved-loops.md), [finding](docs/findings/568-interleaved-return-cleanup.md)) interleaves returns through handlers and loops, closing each cursor before leaving its enclosing handler. Two refusals and 35 witnesses bring the oracle to **312 agree, 6 refuse**; returns from finalizers and jumps across handlers remain refused. `tests/suites/568-return-through-interleaved-loops.cpp` checks order, error precedence, GC and callbacks. **Phase 582** ([phase](docs/phases/582-return-from-a-finalizer.md), [finding](docs/findings/582-finalizer-return-completion.md)) permits a finalizer return to replace a pending normal, return or throw completion, then unwinds the remaining enclosing handlers and iterators. The refusal and 38 witnesses bring the oracle to **379 agree, 5 refuse**; jumps through handlers and closures in catch/finally remain refused. `tests/suites/582-return-from-a-finalizer.cpp` checks completion precedence, scopes, iterators, GC and callbacks. **Phase 592** ([phase](docs/phases/592-finalizer-break.md), [finding](docs/findings/592-finalizer-break.md)) permits guarded break/continue from a finalizer to a while loop without crossing a live handler; one refusal and 24 witnesses bring the oracle to **442 agree, 9 refuse**, with five new guarded refusals. Script `while(true){try{1}finally{break}}` produces `1` in the tree-walker but `undefined` in Node; it remains refused until script completion is corrected. Inlined return-finalizer jumps, jumps across handlers or from catch, jumps with active switches and other target forms remain refused. `tests/suites/592-finalizer-break.cpp` checks completion, locals, handlers, GC and iterators. **Phase 601** ([phase](docs/phases/601-inlined-finalizer-jumps.md), [finding](docs/findings/601-inlined-finalizer-jumps.md)) permits guarded while jumps from one inlined return finalizer by carrying surviving loop fixups through the saved-context restore. The hidden pending return is removed when replaced, and retained for loops inside the finalizer. One refusal and 22 witnesses bring the oracle to **465 agree, 10 refuse**, with two new guards for nested inlining and switches pruned during the unwind. Jumps across handlers, from catch, involving active or pruned switches, to other loop forms, and ambiguous script completion remain refused. `tests/suites/601-inlined-finalizer-jumps.cpp` checks multiple returns, locals, handlers, iterators and GC. **Phase 613** ([phase](docs/phases/613-bytecode-catch-array-binding.md), [finding](docs/findings/613-bytecode-catch-array-binding.md)) compiles catch array bindings without defaults using the existing iterator and lexical-scope cleanup. One refusal and 27 witnesses bring the oracle to **493 agree, 17 refuse**, with eight new guards for defaults, object patterns, direct eval, duplicate names and declarations shadowing active catch-array names. Defaults, object catch patterns, direct eval, such shadowing declarations, closures and jumps from catch remain refused; general VM closure and TDZ semantics remain incomplete. `tests/suites/613-bytecode-catch-array-binding.cpp` checks scopes, finalizers, iterators and GC. **Phase 622** ([phase](docs/phases/622-catch-array-shadowing.md), [finding](docs/findings/622-catch-array-shadowing.md)) admits a single `let` shadow of an array catch binding as the first statement of a deeper block, with a literal or no initializer and no active or pruned switch. It records catch-body depths and the first direct declaration; other TDZ-sensitive cases stay refused. One refusal and 20 witnesses bring the oracle to **514 agree, 26 refuse**, with ten new guards for TDZ, const, declarations and switch stack safety. `tests/suites/622-catch-array-shadowing.cpp` checks nested scopes, handlers, loops, returns and GC.| `src/js/BytecodeCompiler.cpp`, `include/litebird/js/BytecodeCompiler.hpp`, `tools/conformance/bytecode_probe.cpp`, `tools/conformance/verify_bytecode_agreement.py`, `tests/suites/259-bytecode-agrees-with-the-tree-walker.cpp`, `Makefile`, `src/js/VM.cpp`, `include/litebird/js/OpCode.hpp`, `tests/suites/273-the-vm-says-what-type.cpp`, `tests/suites/291-the-vm-switches-on-a-discriminant.cpp`, `tests/suites/384-the-vm-spreads-an-object.cpp`, `tests/suites/397-the-vm-calls-a-tagged-template.cpp` | `docs/phases/259-the-vm-nothing-called.md`, `docs/findings/263-the-vm-was-never-called.md`, [Phase 273](docs/phases/273-the-vm-says-what-type.md), [finding 277](docs/findings/277-the-vm-had-no-typeof.md), [Phase 291](docs/phases/291-the-vm-switches-on-a-discriminant.md), [finding 296](docs/findings/296-the-switch-went-to-an-interpreter.md), [Phase 384](docs/phases/384-the-vm-spreads-an-object.md), [finding 384](docs/findings/384-the-object-literal-had-no-spread.md), [Phase 397](docs/phases/397-the-template-the-vm-never-called.md), [finding 397](docs/findings/397-the-template-the-vm-never-called.md) | The check is `make verify-bytecode`, and `--dump` prints every answer, which is how a case moves from the refused list to the agreeing one. Take the next statement kind from that list, and add its case to `REFUSES` first so the day it works is a failure that says so |
| | | | |
| **`::before` and `::after` generate since Phase 215** (`docs/phases/215-the-icon-that-had-no-box.md`, finding 219): a string-valued `content` makes an inline run — an ordinary `TextBox` with no node, so `textContent` is untouched — appended before the children (`::before`) or after them (`::after`). Measured on the row's own oracle: the Rust Book's icon-only anchor was `800x0` with an empty inline box and is now `800x20` with a line and a text box, and `#a::before{content:"XXX"}` grows the line 30.2 → 63.1. **Phase 364** (`docs/phases/364-generated-content-keeps-a-list-and-reads-the-attribute.md`, finding 364) made `content` a list (`"a" "b"` → `"ab"`), added `attr(name [,fallback])` (with `var()`), `open-quote`/`close-quote`, and made unknown functions a skipped item rather than a poison pill. **Phase 385** (`docs/phases/385-counters-in-generated-content.md`, finding 385) added `counter()`/`counters()` with `counter-reset`/`counter-increment`/`counter-set` and named counter styles (`decimal`, `lower-roman`, `upper-alpha`, etc.) scoped per CSS Lists 3. **Still open:** `url()` in `content` still generates nothing (no replaced element); `::first-line`, `::first-letter`, `::marker`, `::placeholder` and `::selection` match no box; the glyph itself is not drawn when the fallback font has no such codepoint (U+F105 measures the 9.6px the font can draw), which is why the box existing is the claim and not the picture; `list-style-type` outside `content` and implicit HTML `<ol>` numbering remain separate | `src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`, plus layout and paint for the generated box (`src/layout/`, `src/render/`) | holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`) | The row that un-blocks icon-font-only controls — a large fraction of real-world buttons, links and menu items. Glyph-level correctness (the actual glyph) matters less than the box existing and being hit-testable |
| | | | |
| **The geometry a script reads disagrees with the painted layout.** ~~For the APG automatic-tabs biography panel, the after frame paints the paragraph at y≈560 while `getBoundingClientRect().top` reads **2061.4** … likely a stale-layout or origin-kind mismatch.~~ **CLOSED — Phase 243, finding 247.** The premise was wrong and the rect was innocent: on the pinned page the rect and the painted layout box agree to the decimal on every element (Δy = 0 for `#tab-1`, `#tab-2`, `#tablist-1`, `#tabpanel-2`). The real defect was that `getComputedStyle` read a second cascade (`DomStyleBindings.cpp::style_elements_of`) that collected `<style>` only — a `<link rel=stylesheet>` has no `text_content()`, so a page's linked CSS was painted but invisible to script, and `matches()` said `true` for a rule the resolver had never seen. Fixed by loading linked sheets through `DocumentStyles::load_linked_stylesheet`, the layout's own loader. **The holdout gate still fails**, for a new and honest reason: `#tabpanel-2 p` reads `top` 680.5 in a 600px viewport because the tabs lay out vertically (y 498/539/589) and `#tablist-1` reports `784 × 22.5` while its children stack to 181px — two separable `inline-block`/flex sizing defects now unmasked, and better claims than this row was. Oracle: `tests/suites/243-a-linked-stylesheet-reaches-the-script.cpp` (a linked and an inline sheet must answer the same, and agree with the layout; reverting the fix fails it on `linked.display == "none"`) | `src/css/DocumentStyles.cpp` (`load_linked_stylesheet`, `is_stylesheet_rel`), `src/js/DomStyleBindings.cpp` (`style_elements_of`, `sheet_of`, `sheet_text_of`) | holdout-01 re-run 2026-11-23 (`tools/real_pages/holdout-01/README.md`); measurement re-taken 2026-11-15 | Do not remove the assertion: it still catches a real defect, just the layout's rather than the rect's. The `inline-block` layout half of this row is **Phase 274** (below), which fixes the reason a tab row with text beside it split into three lines; the vertical-tab stacking unmasked here is a *separate* flex/`inline-block` sizing defect and is **still open** — the tabs in this row were all-inline-block children, which the fix deliberately leaves on the existing path |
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
| **Adjacent Latin composition asks the font (Phase 234, finding 238).** Unicode canonical pairs are composed before lookups only when the current face has the result. The #284 Latin raw and ink discrepancy is repaired without a font-specific offset. **Latin mark ordering and composition across nonblocking marks are fixed in Phase 266 (finding 270)**, measured by eight exact HarfBuzz matches. Missing-composite decomposition landed in Phase 240. Supported composites expose fully covered canonical parts before later Latin marks in Phase 270 (finding 274), measured at 8/8 exact HarfBuzz matches. Leading Latin-resolved mark spans are ordered in Phase 279 (finding 284), improving the eight-case diagnostic from 2/8 to 8/8 exact matches without inventing a dotted circle. **Phase 267 (finding 271)** turns surviving `U+200C`/`U+200D` joiners into zero-advance invisible glyph slots (`compare.py` 9 to 11 exact matches). **Phase 292 (finding 297)** adds covered Arabic canonical composition and lets `MarkToBase` coverage admit `GDEF` ligature-class targets (`DejaVuSans` 18 to 23 same placements on the 23-case diagnostic, 360 to 484 on `--matrix`). **Phase 432 (finding 432)** zeroes `GDEF` class-3 mark advances after `GPOS` in `arab` runs (`ZERO_WIDTH_MARKS_BY_GDEF_LATE`; `DejaVuSansMono` 0 to 358 of 384 supported matrix pairs). **Phase 442 (finding 442)** extends covered pre-mark and missing-composite canonical decomposition to `arab` and orders `arab` mark spans by OpenType modified combining classes (`27..32 -> 28..33`, `33 -> 27`) plus UTR #53 MCM promotion (`220 -> 25`, `230 -> 26`), bringing `DejaVuSans`/`DejaVuSans-Bold` to 486/486 and 16/16 same placements. **Phase 467 (finding 467)** replaces LTR-compensated RTL mark offsets and cluster-preserving RTL reversal with HarfBuzz `(j, i]` attachment offset propagation, full `[mark_k, ..., mark_1, base]` RTL buffer reversal, and aligned `FontRenderer::shape_text` `pre_reversed` Bidi shaping: all supported `compare.py` (`13/13` Sans/Sans-Bold, `11/11` Mono/Mono-Bold), `hebrew_diagnostic.py` (`5/5`, `--permutations` `12/12`), and `arabic_marks_diagnostic.py` (`23/23`, `--ordering` `16/16`, `--matrix` `486/486` Sans/Sans-Bold and `384/384` Mono/Mono-Bold) cases reach **100% exact raw `match` and `same-placement`**, eliminating all 26 `DejaVuSansMono` and 14 `DejaVuSansMono-Bold` unanchored composite mark origin errors. **Phase 476 (finding 476)** adds Hebrew presentation-form decomposition/fallback (`compose_hebrew`), cantillation/meteg ordering (`reorder_marks_hebrew`), and `U+034F` `CGJ` / default-ignorable hiding (`hebrew_diagnostic.py --extended` `9/24` to `24/24` exact matches). **Phase 501 (finding 501)** generalizes `_hb_ot_shape_normalize` (`COMPOSED_DIACRITICS`) across all non-`dev2` scripts (`grek`, `cyrl`, `kana`, `thai`, `lao `, `armn`, `geor`, `syrc`, `thaa`, `nko `, `Common`-resolved starters), decomposes marks (`U+0340`/`U+0341`/`U+0343`/`U+0344`) in multi-codepoint clusters while preserving covered standalone 1-codepoint marks, implements exact Unicode 17.0 1-step binary `(a, b)` and `has_a` alternate partial canonical decomposition, unifies `_hb_modified_combining_class` (`Thai` `103 -> 3`, `Telugu`, `Tibetan`), and enables `ZERO_WIDTH_MARKS_BY_GDEF_LATE` on `thai`/`lao `: `normalization_diagnostic.py` reaches **30/30** (`32/32` `--with-lao`) exact HarfBuzz matches on `DejaVuSans` (from `5/30` / `6/32`), `DejaVuSans-Bold` (`5/30` to `30/30`), `DejaVuSerif` (`5/30` + `8` `.notdef` to `30/30`), and `DejaVuSansMono` (`4/30` / `4/32` + `8` `.notdef` to `30/30` / `32/32`), with `0` changed pixels in `ink.py`. **Phase 513 (finding 513)** implements `_hb_ot_shaper_thai` (`preprocess_text_thai` `SARA AM` `U+0E33`/`U+0EB3` decomposition and `NIKHAHIT` `U+0E4D`/`U+0ECD` reordering across preceding above-base marks before normalization, legacy Thai `do_thai_pua_shaping` `T0..T3`/`B0..B2` state machines over Windows `U+F700..U+F71A` and Macintosh `U+F884..U+F89E` PUA slots when no explicit `'thai'` `GSUB` script exists while preserving pre-PUA `modified_combining_class`, and GDEF-less Thai/Lao `Mn` mark synthesis + GPOS-less `x_offset -= x_advance` compensation): `thai_lao_diagnostic.py` reaches **20/20** default (`24/24` `--extended`) exact HarfBuzz and `ink.py` matches across `DejaVuSans` (from `2/20` / `2/24`, `51/60` & `63/72` `ink.py` diffs), `DejaVuSans-Bold` (`2/20` / `2/24`), `DejaVuSansMono` (`2/20`, `54/60` `ink.py` diffs), and `DejaVuSansMono-Bold` (`2/20`, `54/60` `ink.py` diffs), plus **16/16** (`48/48` `ink.py`) on Windows and Macintosh synthetic Thai PUA faces. **Phase 534 (finding 534)** implements `_hb_ot_shaper_hangul` (`kTagHang` across all 14 `Script=Hangul` blocks, `preprocess_text_hangul` font-aware `<L,V>`/`<L,V,T>` and `<LV,T>` composition and `<LV>`/`<LVT>`/`<covered LV, T>` + Old Hangul decomposition with 1-glyph-scoped `ljmo`/`vjmo`/`tjmo` `GSUB`+`GPOS` masks, per-jamo `calt` suppression vs syllable/compatibility-jamo preservation, visible Hangul fillers `U+115F`/`U+1160`/`U+3164`/`U+FFA0`, spacing & zero-width `U+302E`/`U+302F` tone reordering and `U+25CC` insertion, and `NORMALIZATION_MODE_NONE` + `ZERO_WIDTH_MARKS_NONE`): `hangul_diagnostic.py` reaches **24/24** default (`3/24` before), **12/12** `--zero-width-tones` (`1/12` before), and **8/8** `--dflt-no-dotted-circle` (`2/8` before) exact HarfBuzz 15.0.0 matches and **132/132** `ink.py` `same-ink-and-advance` pairs (`0` changed pixels at 16/32/64 px). **Phase 547 (finding 547)** publishes HarfBuzz `HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES` source clusters as `TrueTypeFont::PositionedGlyph::cluster` (0-based codepoint index) and `FontRenderer::ShapedGlyph::cluster` (0-based UTF-8 byte offset across multi-byte UTF-8, ligatures, fallback runs, visual RTL and `pre_reversed` Bidi runs): `hb_form_clusters` over the Unicode 17.0 `kGraphemeContinuationRanges` (`331`) and `kExtendedPictographicRanges` (`156`) tables before the Hangul/Thai preprocessors (`U+200C` keeps its own cluster), `merge_clusters_impl`-equivalent `min`/neighbour merging through `GSUB` `Multiple` 1→N and 1→0, `Ligature`, both preprocessors, normalization Rounds 1–3 (with HarfBuzz's stable insertion sort in Round 2), the Arabic MCM promotion and the RTL reversal, and a six-field probe/`compare.py`. `cluster_diagnostic.py` goes **3/20 → 20/20** (`DejaVuSans.ttf`) and **exit 1 → 16/16** (`--synthetic`), `compare.py` **1/13 → 13/13** on `DejaVuSans`/`DejaVuSans-Bold`, and **292/292** supported cases agree on all six fields (`ink.py` **60/60**, `outlines.py` **20/20**, `0` pixels changed). Still open: Indic (`dev2`) two-part matra normalization/reordering. | `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`, `tools/shaping/`, `tests/test_suite.cpp`, `tests/suites/266-latin-mark-order.cpp`, `tests/suites/267-a-joiner-keeps-its-slot.cpp`, `tests/suites/279-leading-marks.cpp`, `tests/suites/432-arabic-mark-advances.cpp`, `tests/suites/442-arabic-mark-ordering.cpp`, `tests/suites/467-rtl-mark-order-and-origins.cpp`, `tests/suites/476-hebrew-normalization-and-cgj.cpp`, `tests/suites/501-general-opentype-normalization.cpp`, `tests/suites/513-thai-lao-shaping.cpp`, `tests/suites/534-hangul-shaping.cpp`, `tests/suites/547-opentype-source-clusters.cpp` | `docs/phases/234-latin-font-aware-composition.md`, `docs/findings/238-latin-composition.md`, `docs/phases/267-a-joiner-is-not-absent.md`, `docs/findings/271-the-joiner-that-was-not-there.md`, `docs/phases/432-arabic-mark-advances.md`, `docs/findings/432-arabic-mark-advances.md`, `docs/phases/442-arabic-mark-ordering.md`, `docs/findings/442-arabic-mark-ordering.md`, `docs/phases/467-rtl-mark-order-and-origins.md`, `docs/findings/467-rtl-mark-order-and-origins.md`, `docs/phases/476-hebrew-normalization-and-cgj.md`, `docs/findings/476-hebrew-normalization-and-cgj.md`, `docs/phases/501-general-opentype-normalization.md`, `docs/findings/501-general-opentype-normalization.md`, `docs/phases/513-thai-lao-shaping.md`, `docs/findings/513-thai-lao-shaping.md`, `docs/phases/534-hangul-shaping.md`, `docs/findings/534-hangul-shaping.md`, `docs/phases/547-opentype-source-clusters.md`, `docs/findings/547-opentype-source-clusters.md` | Font-aware OpenType normalization (`COMPOSED_DIACRITICS`) across non-Indic scripts and `_hb_ot_shaper_hangul` (`NORMALIZATION_MODE_NONE`), not full browser pixel conformance. A joiner or `CGJ` is a zero-advance glyph slot, never nothing; visual RTL emits `[mark_k, ..., mark_1, base]` with `(j, i]` propagated offsets; legacy Greek `0x03B1` controls in `266`/`279` were updated alongside a deferred `0x0915` `dev2` control |
| | | | |
| **Missing Latin composites use covered canonical parts (Phase 240, finding 244).** Same-face canonical decomposition removes .notdef only when every part is covered; existing glyphs stay intact. **The stacked-mark discrepancy is fixed in Phase 250 (finding 254):** executing GPOS in lookup order instead of type batches makes all seven reduced cases match HarfBuzz. **Phase 501 (finding 501)** extends covered 1-step and alternate partial canonical decomposition across non-Indic scripts (`docs/phases/501-general-opentype-normalization.md`), and **Phase 534 (finding 534)** adds font-aware Hangul syllable/jamo decomposition (`docs/phases/534-hangul-shaping.md`). | `src/render/FontRenderer.cpp`, `tools/shaping/decomposition_diagnostic.py`, `tools/shaping/normalization_diagnostic.py`, `tools/shaping/hangul_diagnostic.py` | `docs/phases/240-latin-covered-decomposition.md`, `docs/findings/244-missing-latin-composites.md`, `docs/phases/501-general-opentype-normalization.md`, `docs/findings/501-general-opentype-normalization.md`, `docs/phases/534-hangul-shaping.md`, `docs/findings/534-hangul-shaping.md`, `docs/phases/547-opentype-source-clusters.md`, `docs/findings/547-opentype-source-clusters.md` | The seven-case Latin diagnostic, 32-case general normalization diagnostic, 44-case Hangul diagnostic, and 36-case source-cluster diagnostic (`20` DejaVu plus `16` synthetic, Phase 547) pass; Indic (`dev2`) normalization, Indic/USE feature staging and cross-font fallback remain separate. |
| | | | |
| **An inline-block sits on the line since Phase 274** ([`docs/phases/274-an-inline-block-sits-on-the-line.md`](docs/phases/274-an-inline-block-sits-on-the-line.md), finding 278): `is_block_level_box()` in `src/layout/LayoutTree.cpp` answered "does this child interrupt an inline formatting context?" from the child's **box type**, and `display: inline-block` is built as a `BlockNode` -- so `normalize_block_children()` wrapped every inline-block in an anonymous block and `split_inline_box_around_blocks()` lifted it out of its line. A parent whose children were all inline-blocks took the inline path and rendered correctly, which is why the name's own demo page looked right; **mixed content** did not. `Click <button>OK</button> to continue.` (a UA-default inline-block) was three stacked blocks **60px** tall with the button at (8, **28**), and is one **20px** line with it at (**51.2**, 8); a 120px badge in a sentence went 60.0 → 20.0, two badges 100.0 → 20.0 side by side, and the next block on the page 268 → 108. CSS 2.1 §9.2.2.1 makes inline-block atomic **inline**-level and §9.2.1.1 says only a block-level box interrupts a line. Nothing else needed changing: `establishes_ifc()` already counted such a child as inline content and `collect_items()` already emitted it as one atomic item with a paint-order guard -- two of three components were right, which is what made it read as working. The guard names `is_inline_block()` rather than `ComputedStyle::is_block_level()`, which would also have swept in `table-caption`/`table-column`/`table-column-group` (§17.4 block-level, unmeasured here). **Closed in Phase 503** ([`docs/phases/503-inline-block-baseline-padding.md`](docs/phases/503-inline-block-baseline-padding.md), [finding 503](docs/findings/503-inline-block-baseline-missed-padding.md)): baseline-aligned fragments now use the final line baseline, and an inline-block contributes the baseline of its last in-flow line box (or its bottom margin edge when empty), so its own `padding-top` growth moves the surrounding text baseline. The suite `tests/suites/503-inline-block-baseline-padding.cpp` asserts the nested and surrounding baselines coincide. Checked later in Phase 627 (a documentation correction, no engine change), and not a defect on `main` `5379ff8`: the **vertical stacking of all-inline-block tabs** that holdout-01 H2 (W3C APG automatic tabs) reported at `771fb6f` and `a76e893` does not reproduce. Its four tabs share one row, and the H2 driver steps pass (the biography is visible, and `getBoundingClientRect().top` of `#tabpanel-2 p` is 330 in a 600px viewport, not 2061). The earlier note was stale, and no code changed. The page's dynamic `import()` error is a separate open item. Oracle for the original inline-block-in-flow fix: `tests/suites/274-an-inline-block-sits-on-the-line.cpp` -- one line not three, the box on the line not below it, the box after the text not stranded at the left edge, two boxes sharing a line, and the control that a real block child still rebuilds the parent as anonymous block / block / anonymous block; **reverting the fix fails it on `sentence->line_boxes.size() == 1u`**. 414/414 suites on the rebased tree, WPT 9569/9824 unchanged, reftests 64/66 + 40/41 -- **identical with and without this change**, so the fix is reftest-neutral and those numbers are #327's, not this phase's | `src/layout/LayoutTree.cpp` (`is_block_level_box`) | `docs/phases/274-an-inline-block-sits-on-the-line.md`, `docs/findings/278-the-line-that-was-split.md` | The predicate is the narrow one; a broader `display`-based rewrite is a claim of its own, and it must bring the `table-caption` reftest that grades it |
| | | | |
| **An array's non-writable `length` was written through, since Phase 428** ([`docs/phases/428-an-array-length-that-may-not-be-written.md`](docs/phases/428-an-array-length-that-may-not-be-written.md), [finding 428](docs/findings/428-an-array-length-could-be-written-through.md)). §10.4.2.4 refuses a new length when `oldLenDesc.[[Writable]]` is false (step 3.b), and this engine had step 3.a (`RangeError`) in **both** of its copies of the algorithm and 3.b in neither — so `defineProperty(a, 'length', { writable: false })` was recorded, `Object.getOwnPropertyDescriptor` reported `writable: false`, and the write went through anyway: `defineProperty(a,'length',{value:12})` grew the array to 12, `defineProperty(a,'0',{value:1})` grew it to 1, and `a[0]=1` grew it again (silently in sloppy mode, throwing nothing in strict). `Object.freeze` gives the length that same bit; **`Object.seal` does not** — it leaves the length writable and makes the places non-configurable, so a sealed array may grow and may not shrink (step 4.c) — and a fix that reads one flag for both breaks one of them. Six reads of bits that were already there, in `define_own_property` (`BuiltinsObject.cpp`) and `JsValue::set_property` (`JsValue.cpp`). The two paths answer differently on purpose and both ways match Node v22.22.3: `defineProperty` of `-1` on a read-only length is a `RangeError` (3.a first) while a strict assignment of `-1` is a `TypeError`, and `defineProperty(a,'length',{value:a.length})` is allowed by step 3's `SameValue` test while `'use strict'; a.length = a.length` is not — `[[Set]]` never enters the algorithm at all. test262 on one tree, fix stashed then applied: 15,185 → **15,199** of 15,686, **+14 fixed, 0 broken**, all 14 `length` cases (7 `defineProperty`, 7 `defineProperties`); `make test` **479/479**; `js-conformance` 1,153/1,158 and `dom-conformance` 678/678 unchanged. **Still open, measured:** an **attribute written on `length` never reaches the property-map entry** — the `{ writable: false }` branch writes `PropertyMap::Writable`, the opposite of what was asked — so `defineProperty(a,'length',{writable:true})` on a read-only length changes nothing and Node throws where this engine answers 0; `freeze`/`seal` likewise only set cell flags and never write the entry; and a definition adding a place to a sealed or frozen array is silent where Node throws. 15 further cases are `{ enumerable: true }` on `length`, which reaches no value-bearing block at all because step 3 delegates it. **Closed in Phase 451 (finding 451):** `define_own_property` now validates the array's fixed length attributes before the dense-array shortcut, stores the non-writable bit in the property map, refuses an attempt to restore writability or make `enumerable`/`configurable` true, and routes additions on non-extensible arrays through the ordinary rejection path. The new suite checks both `Object.defineProperty` throwing and `Reflect.defineProperty` returning false, plus sealed length growth. See [`docs/phases/451-array-length-descriptor-attributes.md`](docs/phases/451-array-length-descriptor-attributes.md), [`docs/findings/451-array-length-descriptor-attributes.md`](docs/findings/451-array-length-descriptor-attributes.md), and [`tests/suites/451-array-length-descriptor-attributes.cpp`](tests/suites/451-array-length-descriptor-attributes.cpp) **Phase 587 (finding 587)** additionally fixes the separate coercion-order defect: both paths now perform ToUint32 and a fresh ToNumber of the original value before reading the current descriptor, and assignment rereads writability after hooks. The 199-check suite covers six entry points; paired test262 gains both array-length coercion-order tests (1,811 → 1,813 of 1,823 selected, zero losses). See [`docs/phases/587-array-length-coercion.md`](docs/phases/587-array-length-coercion.md), [`docs/findings/587-array-length-was-converted-once.md`](docs/findings/587-array-length-was-converted-once.md). | `src/js/BuiltinsObject.cpp` (`define_own_property`, the `length` block and the shrink branch), `src/js/JsValue.cpp` (`JsValue::set_property`, the array branch) | [`docs/phases/428-an-array-length-that-may-not-be-written.md`](docs/phases/428-an-array-length-that-may-not-be-written.md), [`docs/findings/428-an-array-length-could-be-written-through.md`](docs/findings/428-an-array-length-could-be-written-through.md), [`tests/suites/428-an-array-length-is-not-writable.cpp`](tests/suites/428-an-array-length-is-not-writable.cpp); Phase 249 / finding 253, Phase 265 / finding 269, Phase 388 / finding 388 | Two copies of `ArraySetLength` is why one missing read was six wrong answers: a fix to one path leaves the other, and every probe must go through **both** (`a.length = v` and `Object.defineProperty(a,'length',…)`) or it will miss half of them. Steps 3.b and 4.c are different refusals reached by `freeze` and `seal` respectively — do not collapse them. A suite's cases must collect into an array the C++ asserts is empty: an uncaught throw is printed and the run still reports the suite **PASSED**, so a throwing suite passes whatever it finds. The stale-report trap is real — this fix was first credited with +49 against a test262 report from a *different* build; measured on one tree it is +14 |
| | | | |
| **Four `Object.prototype` methods (`hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`) refused `null`/`undefined` receivers, since Phase 445** ([`docs/phases/445-the-receiver-that-had-to-be-an-object.md`](docs/phases/445-the-receiver-that-had-to-be-an-object.md), [finding 445](docs/findings/445-a-false-answer-where-an-object-was-required.md)). `Object.prototype.toLocaleString` already threw `TypeError` on `null`/`undefined`, but these four called `self()` directly, returning `false` (or the raw primitive for `valueOf`) instead of `ToObject(this value)`. `as_object` in `src/js/BuiltinsObject.cpp` now throws `TypeError` on `null`/`undefined` and wraps primitives via `js_to_object`, while preserving step-1 ordering (`ToPropertyKey` before `ToObject` in `hasOwnProperty`; non-object argument returns `false` before `ToObject` in `isPrototypeOf`). `toString` (§20.1.3.6) uses `ThisObject` and remains exempt. `make test` **493/493**; test262 **15,223 / 15,686** (+12 fixed, 0 broken vs `e610b56`). | `src/js/BuiltinsObject.cpp` (`as_object`, `hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`) | [`docs/phases/445-the-receiver-that-had-to-be-an-object.md`](docs/phases/445-the-receiver-that-had-to-be-an-object.md), [`docs/findings/445-a-false-answer-where-an-object-was-required.md`](docs/findings/445-a-false-answer-where-an-object-was-required.md), [`tests/suites/445-object-prototype-methods-refuse-null-and-undefined.cpp`](tests/suites/445-object-prototype-methods-refuse-null-and-undefined.cpp) | `ToPropertyKey` in `hasOwnProperty` and the non-object argument check in `isPrototypeOf` must run before `ToObject(this)` |
