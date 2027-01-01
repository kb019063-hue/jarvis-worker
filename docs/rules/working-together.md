# Working together: a name, the watch, the landing session

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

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

**Since 10 December 2026 only a landing session merges, watch or no watch:
nobody merges their own pull request.** Until then an agent that was
finished while no watch was on merged its own, when `merge N` had said
"ready": main in the head and every job of CI passed on it. Neither is the
trial a watch runs, in the reference browser, on `main` and with the pull
request (`docs/rules/landing.md`). From 8 to 9 December five pull requests
merged that way each lost cases `main` had as the browser has them: #940
(sixteen of 44 questions about text in an svg), #944, #949 (23 media
queries that were true), #952 (two painted boxes) and #983 (five values of
`column-count`). Each had passed everything it was asked. On 9 December the
person decided that everything lands through a watch, now that there are two
landing sessions and one of them runs long watches. With no watch on, a
finished pull request waits as it is; `merge N` says so and never "ready".

**GitHub itself refuses the merge** since 10 December 2026, 03:20 UTC,
when the person added the gate to the rule on `main` ("the base branch
policy prohibits the merge" is what `gh pr merge` prints, and "Required
status check "Lands through a watch" is expected" is GitHub's own
answer): the commit status `Lands through a watch` on the head,
which no run of a pull request gives and a watch gets right before it lands
it (`tools/ci/gate.py`; `docs/rules/landing.md`, "The gate"). It was built
on 10 December because the rule alone did not hold for twenty minutes: #1004
and #1014 were merged by their agent under two watches, with "do not merge"
as the tool's last line. Under the gate GitHub reports BLOCKED of every
finished pull request until a watch takes it; `merge N` says that this is
the gate, that nothing is wrong and that nobody is to be told.

Since 23 November, **while a watch is on, one session merges and nobody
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
     taken, it is, run or no run.

     **Read those comments again immediately before you push, not once a
     turn.** On 29 December 2026 #1555 was taken into the 03:38 lot as head
     `8ac6d9a`, the note posted at 03:38:24. Its agent had looked at the
     board at 03:17, found nothing, and did not look again: at 03:41 it
     merged `main` in and at 03:45 pushed a document, each of them the thing
     the note forbade. `watch.sh` leaves alone a head that moved after it was
     taken (`pushed_after_ready`), so the pull request lost its place in that
     lot and waited until 04:21 to be taken again, for two commits whose
     combined content was one paragraph of prose and `main`, which the lot
     already had. What was missing was not judgement but the call: one
     `gh api repos/…/issues/N/comments` immediately before each push. It
     costs a second, and it is the only way to know that the branch you are
     about to move is spoken for.

     **If you find a fault in it after
     that, take it back before you push**: `gh pr ready N --undo`, and
     `WIP:` in front of its title again. The landing session's next
     look puts it out of its lot, and nothing of it is merged; a push
     alone may come a second after the merge. Wait with
     `python3 tools/ci/check_pr.py landed N`, which looks for up to four
     minutes and says one of five things:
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
     - nothing yet, and no watch is on any more: run it again all the
       same, **for an hour after the watch has ended** ("A watch that
       ends does not end the wait", below);
     - no watch has been on for an hour: #N waits for the next one, as in
       the next point;
     - a note that is no return (exit 4): something was written about
       #N, in #N or on the board, since your last word there: what a
       trial found beside another's watch, a question, "merge `main`",
       a `holds` that asks something for the next slice. Read it whole,
       do what it asks (when that is a push: take #N back first, as
       above), answer in #N in one line with your name first, and run
       it again. The lines stay until you have answered, and your line
       tells the landing session that somebody is there;
     - nothing yet: run it again, **for as long as the watch is on**.
       Until 11 December 2026 this said "after an hour of that, end the
       turn". The person that day: agents "leave the pr open and ready
       for the lander to merge and then report to the user. Because of
       this, they miss comments or sent backs unless the user sends a
       message to wake them"; while a watch is active "they shouldn't
       stop and report to user until they confirm lander approves and
       will merge. This way, they can mend their fixes and read
       comments." In that night's two watches seven pull requests went
       back or were asked to merge `main` (#1012, #1000, #1044, #1035,
       #1041, #1042, #1007), and two hours later six of them stood as
       they had gone back. So the watch's end ended the wait, not an hour
       of yours; since 11 December, 15:00 UTC, an hour after the watch's
       end does (below). `--wait 1500` makes one call of it 25 minutes
       long.
   - **`do not merge: no watch is on …`** #N is finished, and the next
     watch takes it as it is: push nothing more to it, do not merge `main`
     into it, however far `main` has moved. **When the line says that the
     last watch ended less than an hour ago, wait with `landed N`**, as
     above; otherwise end the turn and tell the person that #N is
     finished and waits for a watch, and **when the person writes to you
     again, whatever they write, begin with
     `python3 tools/ci/check_pr.py`**: on the branch of an open pull
     request its last lines say that it was sent back, and what was
     written about it since your last word there.

     **A watch that ends does not end the wait (11 December 2026, 15:00
     UTC).** The person, that afternoon: "hope the new rule I added is
     being used because right now I'm still telling an AI agent to check
     what lander has told it". It was being used, and it leaked. Used:
     in the watch of 07:39 to 08:42 Sanderling answered each of four
     notes on #1056 within three minutes, Sandpiper, Tolvane and Hobby
     answered "this watch does not reach #N" within six, Pipit answered
     a `holds` within two. Leaked: `landed N` said "no watch is on, end
     the turn" the minute the status comment said OFF, and that day the
     watches of the two landing sessions followed one another with two
     or three minutes between them, three times out of five (04:30 and
     04:32, 06:35 and 06:38, 07:37 and 07:39; once 42 minutes, once six
     hours). #922 and #1000 were made ready at 07:36 and 07:35; whoever
     waited was told at 07:37 that no watch was on; at 08:17 and 08:34
     the watch that had begun at 07:39 sent both back, to nobody. #990,
     #975, #1021 and #1007 went back between 06:55 and 07:29, within the
     hour after the end of 06:35. Seven hours later none of the six had
     a word from its agent, and each needed the person to wake it and to
     say what to read.

     So, since that hour: `landed N` goes on for **an hour after the
     last watch ended** (`WAIT_ON_MINUTES` in `tools/ci/check_pr.py`;
     counted from the minute of the OFF line, from the announced end of
     a watch that never said OFF, from the minute one went quiet) and
     says until when; `merge N` and the status comment of a watch that
     is off say the same; and `check_pr.py` with no argument, which
     every turn begins with, ends with what was written to the agent
     whose branch it is run on, so that when the person does have to
     wake one, any word will do. What it costs: a look every two
     minutes is about four answers of GitHub's, some 120 an hour for
     each agent that waits, of the 5,000 of each kind that all sessions
     share. What it does not close: a watch that begins more than an
     hour after the last one ended finds only the agents the person
     wakes. The hour is the person's to change.

     Until then this point also said, and it stays true: from 8 to 9
     December five pull requests their agents merged with no watch on
     lost cases `main` had right; only a watch tries one in the browser.
     Until 10 December
     2026 this line was `ready: gh pr merge N --merge`, and the agent
     merged; `merge N` then also said `not ready` when `main` had moved,
     and the agent merged `main` in, twice at the most. Neither is said to
     an agent any more: a `main` that has moved is the landing session's,
     which tests the pull request merged with `main` as it then is. Only a
     landing session's own asking (`merge N --landing`, from
     `tools/watch/watch.sh`) is answered "ready".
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
   sandbox that is new, and takes up a watch whose turn was cut off
   (`takeup.sh`: the head that was pushed last, the watch's own commits,
   the carried, the rows of the lots that landed), `poll.sh` is one look
   at everything that can
   change, `look.sh` is what of that has changed since the look before,
   with the lot and the sandbox, `sandbox.sh` builds the lot there and
   runs its suites and a member's own check, `readpr.sh N` is the
   reading of a pull request before it is taken, and `mkbody.sh` writes
   the text of the watch's own pull request at the end. At every look,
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
     (`tools/watch/sandbox.sh`) says in two to four minutes what the run
     will say in five about the unit suites of the plain build;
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
     a lot that fails with it, or more wrong with it than a row can say
     (the point after the next). #N is then left alone until its head is
     another commit. Its agent is waiting (point 3) and reads the line
     within four minutes, which is how long `landed N` looks. **If nobody
     has answered after a quarter of an hour**, its turn ended before the
     watch did (it had left #N finished, for a watch to take): then it is
     carried, if it can be (below), or it waits for the person, who learns
     of it from the report at the end. **And there is no wait for one
     whose agent is known to be gone**: it wrote on the board or in #N
     that it leaves #N to the watch, or #N was finished before the watch
     began with no watch on (its agent was told to end the turn, point
     3; one that finished while a watch was on waits for as long as it
     is on, since 11 December 2026). Until 6 December 2026 the wait was half an
     hour for every one of them; the person left the length to the
     landing session that day. A watch is an hour to an hour and a half
     and builds its last lot twenty minutes before its hour, and a
     carried pull request rides on that lot only: with half an hour, one
     that went back after the first half hour of a watch could not be
     carried in it. And of the twelve that were finished when that day's
     second watch began, at 14:29 UTC, the newest had been left for it
     nearly seven hours before: for those the half hour was a wait for
     nobody. An agent that is there has answered within a quarter of an
     hour each time it was measured (#317, twice in twelve minutes on 24
     November; #837 in eight on 6 December). `cands` says it of a head
     that went back that long ago and has not moved;
   - **what went back and GitHub would still merge is made a draft**, by
     the line that sends it back (`watch.sh sendback` asks GitHub, makes
     it one and says so in the line; the person left this, too, to the
     landing session on 6 December 2026). That is a pull request that
     went back for what it does: the lot fails with it, or the trial
     found it out. Its agent mends it, pushes, and makes it ready with
     that push (`gh pr ready N`), as with any pull request it has
     finished; `watch.sh ready N` does it for one whose agent forgot.
     One that went back for a conflict is left as it is: GitHub refuses
     that merge by itself, and a draft is out of every lot, the last one
     too, where it would be carried. Until that day a pull request that
     had gone back stayed as it was, green and without `WIP:`. `merge N`
     says no to the head that went back only while a watch is on, so
     from the minute the watch ended that very head was "ready" to its
     agent; and to every list it was a pull request waiting to be
     landed, which `cands` knows better only from the lines of the board
     (on 24 November #366, sent back eight hours before for a crash, was
     put into a lot for thirty seconds). A draft says the same to GitHub,
     to the lists and to whoever asks to merge it;
   - **a pull request that breaks something `main` has right goes back,
     whatever else it mends, and no row is written for what it breaks.**
     The person, 8 December 2026: "I'm having second thoughts about
     having things which makes main worse land and become a row", and
     then: "Change it". The rule has been both ways, so here is how it
     went. From 5 December such a pull request went back, whatever its
     lanes said: #817, #826, #820 and #837 had each passed every lane
     and drew or answered worse than `main` on a page written for the
     trial. On 6 December the person, asked whether it may land: "yes.
     But you should tell the agent which did that. I'd have to retire
     since clearly it's not good, unless there's some reason", and until
     8 December it landed, with a row for what it made worse and a line
     that asked its agent why. Four landed so: #845 (a `not` or a name
     in a container query dropped; mended a day later, by another
     agent, in #876), #857 (mended by its agent the same day, in #864),
     #817 (`all: revert`; on `main` for two days, until #893), and #876,
     of which the landing session was wrong: it had judged by its own
     reading of a standard, and the pull request was right. A fifth,
     #870, was carried on the person's word after a trial of the same
     kind ("42 of 45 queries, none lost"), lost 28 of 96 queries a page
     writes when it was held against a browser, and was reverted the
     next day. So:
     - **worse is measured, and against a browser.** A trial's page is
       run in the reference browser, on `main` and with the pull request
       (`tools/watch/try.sh DIR/NAME`, which an agent runs as well,
       before it calls its work finished), and `tools/watch/compare.py`
       says what was mended and what was LOST;
     - **it is counted by the case.** A case is a whole answer: one
       element under one rule with every property that is read of it,
       one query, one host (`try.sh --cases SEP` groups the lines of a
       page so). A case that `main` has as the browser has it and the
       pull request has not is lost, and one lost case sends the pull
       request back, with the case in the line that does. A line that
       turns the wrong way inside a case `main` already had wrong is no
       loss: #893 read `margin-left: 40px` of a `ul` under `all: revert`
       where `main` read `0px`, in a case that was wrong on `main` too
       and is wrong in that line now. Counted by the line it would have
       gone back, and `main` would have kept the 1,072 lines of 5,880
       in which it differed from the browser, where it differs in 86
       now (the note of 8 December in #893 has the count). Such a line
       is told to the agent and written into the row it was working on;
     - **right is what the page gets, whatever gives it to `main`.** A
       case that `main` answers as the browser does only by coincidence
       is right all the same, and losing it sends the pull request back.
       On 8 December 2026 #930 made `getComputedStyle(el, '::after')`
       answer for the generated box: `main`, which answered for the
       element, had the width of a clearfix and of an overlay right
       because the element is as wide, and #930 read `auto`. #951 made
       a container's height queries work: `main`, for which none was
       ever true, had `(height > 50)` right. Each went back for those.
       The person left the reading to the landing session ("I want you
       to decide that. I agree with whatever you decide"), and it is
       this one for two reasons: the page that asks gets a wrong answer
       where it had a right one, whatever the cause; and the other
       reading has the landing session judge why `main` is right, which
       is its own reading of the code where a measure is wanted;
     - **since 14 December 2026 one such case lands, with a row**: the
       one a control page shows to be a fault `main` already has by
       another door (the entry of that day under "Since 30 November
       2026", below; `docs/rules/landing.md`, "What a pull request
       shows and did not make"). The control is the measure the second
       reason asks for;
     - **the browser is not followed where it is the one that
       deviates**, and each time that is said, in #N and in the report:
       a `td` under `all: revert` reads `padding: 1px` here and in
       HTML's own sheet, and `0px` in Chromium. Where no browser can be
       asked (a terminal's cells, what a script computes) the measure is
       a second implementation (Node, Unicode's tables) or the rule the
       pull request itself states, and the note says which;
     - **a row is for what a pull request leaves undone, never for what
       it breaks.** What a trial finds that is older than the pull
       request has a row as before, written by the landing session in
       its own branch (`docs/tasks/W-a-few-words.md`, W the watch's own
       pull request), and lands with the lot;
     - one that an agent merged itself with no watch on, and that turns
       out to have made `main` worse, gets a line that begins
       `Lander: #N made main worse in one thing:`, with the page and
       both answers (`watch.sh worse N FILE`, which puts that line on
       the board as well), and its agent is asked for the reason. A
       reason is something that was weighed and can be read: the
       references disagree, the other answer breaks more, the write-up
       said it would. "Every suite passes" is none. The report to the
       person names the agent and the reason, or that none was given.
       Retiring is the person's, as closing is. **A revert is a pull
       request like any other: it is tried in the browser before it is
       recommended or made.** On 8 December 2026 the landing session
       recommended reverting #940 for four lost cases, the person
       agreed, and the revert, which passed every suite and lane, took
       the text of a floated or absolutely positioned `span` out of the
       paint (16 of 54 words on a page of 22 shapes). #940 stayed, and
       what it left wrong is a row;
     - and it goes back, as it always did, when what it is for does not
       hold, for a page that does not finish (#820, 6 December: a nest
       of fourteen `div`s under one `@container` rule was not laid out
       in twenty seconds, where `main` takes 0.01 s), for a crash, and
       for another pull request's suite that fails with it;
   - **the record.** The person, 6 December 2026: "You should also look
     out on the other agent which messes up on your side. Atp, we need to
     root out the less good ones." Retiring is the person's, and what it
     is decided on has to be something the person can read and check: a
     landing session remembers one turn. So three kinds of line say that
     something was wrong with a pull request, each written by
     `tools/watch/watch.sh` in #N and on the board:
     `Lander: #N is yours again (head abc1234): why` (`sendback`),
     `Lander: #N made main worse in one thing: what` (`worse`: the note
     in #N, its first line on the board) and
     `Lander: #N was merged against a rule: which` (`rule`).
     `python3 tools/watch/record.py [--since DAY] [--answers]` reads the
     board for them and prints, name by name: what the agent merged in
     those days, how often one of its pull requests went back for a
     conflict (the order things came in, nobody's fault, and counted
     apart for that), how often for what was in it, how often it made
     `main` worse, how often it merged against a rule; then every such
     line, the newest first, and with `--answers` what its agent said to
     it in #N or on the board. It judges nothing. It cannot see what was
     said in other words, a fault no trial found, or whether a reason is
     a good one. The report at the end of a watch has its table. Since 4
     December it counted, when it was written: 118 pull requests merged
     under 29 names, twelve that went back (two of them for a conflict),
     three that made `main` worse (#845, #857, #817) and one merged
     against a rule (#859);
   - **a merge against a rule is two things `watch.sh between` now
     calls `!!`**: one made while the watch is on and not by the landing
     session, and one made on the short run of a pull request that
     changes more than documents (`merge N` starts every job and says
     "not ready" until they have passed). On 6 December, at 15:05:58
     UTC, #859 was merged by its agent five and a half minutes after its
     last push, with eleven of its twenty-two jobs skipped, while a
     watch was on and 27 seconds after the run of a lot of nine had
     passed: `main` moved under the lot, which was built and run again,
     and `between` said "ok #859", because `main` was in its head and
     nothing had failed;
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
     Until 10 December 2026, when no watch was on, `merge N` started every
     job on the agent's head (it put the label `lot` on and took it off: a
     run that taking a label off started is the whole one) and said "not
     ready" until they had passed: nobody merged on a short run. Since then
     an agent merges nothing, and every job runs on the lot. The reason for
     the short run is the queue: a run was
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
     **And at that hour it does come**: the lot in test then is the last,
     and what becomes finished behind it is left to its agent or to the
     next watch. The hour is moved once at most (`watch.sh start` with
     another hour moves it, and refuses the second move). On 4 December
     a watch moved its hour four times, each time for a pull request
     that had just become finished, and its turn was cut off in the
     middle of a lot: for six hours the board said ON, seven finished
     pull requests waited, and nobody had a report.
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
     agent is told that no watch is on (point 5), and that its finished
     pull request waits for the next one.

   **Carried.** A finished pull request whose agent is gone (a quarter
   of an hour without an answer, or known to be gone: "what it cannot
   land goes back", above), and whose conflict needs no judgement (the suite count of `README.md`; a row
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

   A conflict in a ledger of answers that may only fall
   (`tests/computed/ledger.txt` and its like), which two pull requests
   have each made shorter, is carried by `tools/watch/carry_ledger.py`:
   the entries the pull request took out are taken out of the ledger as
   it is in the lot, the count in its head is written again, and anything
   else (an entry it added, a head it changed in another way) is refused.
   It does not run the engine: whether the ledger is exact is said by the
   lane, in the sandbox and in the lot's run. And a carried pull request
   is tried first like any other, the more so when no CI run was ever on
   its code. On 5 December #817 had gone back for that ledger (#818 had
   landed its twelve answers first) and its agent's turn had ended. With
   the ledger carried the lane counted 63 and called it exact, and all
   827 suites passed. It was not carried: on a page written for the
   trial, a `color` and a `font-size` declared after `all: initial` were
   lost to layout and paint, which `main` had drawn right.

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
   a slow machine is not a broken `main`: do nothing. Nor is a job that
   passed on the same tree before the merge: when the head that was merged
   had `main` in it, the merge has that head's tree, and a job that passed
   there and failed here is a test that fails sometimes. The line then
   begins "`main` is not broken" and names the run in which the job
   passed; you branch and measure as usual, and write the test that
   `run_report.py` names on the board, unless a line there has it. The
   landing session mends it at its next watch. (On 5 December `main`'s own
   run failed after #826's merge at 18:11 UTC, in one sanitizer job that
   had passed on the same tree forty minutes before: a suite #822 had
   brought waited for the first message of a worker that sends four, and
   on a slow machine read the answer off the first. The line said "`main`
   is broken" for eight hours, GitHub allowed no rerun, and an agent's new
   branch waited until the person said "watch".) The line looks at the
   runs since as well: a test that fails sometimes passes in some of
   them. When runs on two other commits have failed in that job and none
   has passed it, the line says that something outside the tree has
   changed, a date that a test has passed, a download, a runner, and
   that nothing can be merged: say it first in your reply. (On 6
   December, an hour after the tool had learnt to say "not broken", a
   test of the landing session's own failed in every run from 03:04 UTC
   on: its board was dated 4 December and the tool it tests reads "since
   two days ago". `main`'s own run on the merge of #829 was the first to
   fail, the tree had passed seventeen minutes before, and "not broken,
   go on" would have been the tool's answer. #831 mended the test at
   03:37.) A merge that should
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

## Since 30 November 2026

- **30 November 2026: a name that two chats signed, and a chat the person
  could not find.** Two chats signed "Sorrel". One has had the name since 23
  November (#243 to #564, the canvas pull requests among them). The other
  took it on 28 November (#556, #571, #590, #605, #621, which have "Sorrel
  owns this" in their text); the search of point 1 would have found it
  taken. On 30 November the person went through the chats to have them
  continue, and could not find the second one to tell it to take another
  name: its replies did not begin with its name. They found it by the pull
  request it had opened. Point 1 says since then what the name at the head
  of a reply is for: the person has many chats, and finds one by it.
- **3 December 2026: a chat the person retired twice in one day, and the
  names no tool knew.** At 02:15 UTC a new chat, Sanderling, wrote on #630
  and on the board that Vega was retired on the person's word, and took its
  open row on in #670. At 17:20 the person told the landing session the same
  ("Also retire vega. He's retired"): nothing was open under the name, its 28
  pull requests were merged or closed, the last on 30 November, and no branch
  held work without a pull request, so there was nothing to close. The first
  telling stood in two comments, one of them on a merged pull request; no
  list and no tool said it, and the person had no way to see that it was
  done. The same day the person retired the chat that had been Cedar since
  22 November. It had opened #671 at 02:16 under a new name, Myna, and the
  person asked whether it was losing its context; #671 held one empty commit
  and was closed at 14:40. Had either chat been continued by mistake, its
  next pull request would have been taken like any other. Since then
  `tools/ci/retired.txt` has the names (Rowan, of #367, is there too), one
  line each, written on the person's word; `check_pr.py` reads `main`'s
  copy, and `claim N` and `merge N` say NO to a pull request under one of
  them, the list marks it and names them all, and `check_pr.py watch` puts
  it under "not now", so no landing session takes it. A chat that is told
  NO for its own name stops and tells the person. The search of point 1
  already kept another chat from taking such a name: every pull request the
  retired chat opened still carries it.
- **8 December 2026: a second landing session, and one status comment.**
  The person made Junco a landing session beside Lander: "you are the
  which has the bigger authority, it doesn't make rules or change
  anything, it just lands only that's why it will run longer. You are
  both watching together and you are the supervisor." Until then every
  tool took the landing session to be one. They take their name from
  `WATCH_NAME`, so a second could run them as they were, and that was the
  fault: the board has one status comment, every agent's answer hangs on
  its last line, and `check_pr.py watch --beat` rewrote it for whoever
  asked. Two watches at once would have taken it from one another at
  every look, and the first of them to end would have told every agent
  "no watch is on" while the other's lot was in its run, which is how
  #478 and #481 came to merge `main` into heads that a lot was testing.
  Since that evening's watch `--beat` and `--off` refuse a name that is not
  the one the status bears while that watch is on (`anothers_watch`):
  one watch holds `main` at a time, and the other session works beside
  it with notes alone. The first version of this did nothing when it was
  tried: `watch.sh` had never passed its name to `check_pr.py`, so a
  watch under `WATCH_NAME=Junco` signed the status "Lander" and was told
  nothing (the trial, at 23:00, moved the hour of the watch that was on
  for two minutes). It passes the name now, and when the status is
  refused it ends with 8 before anything is built, sent back or merged. Who does what, how one asks the other, and how a
  watch is run step by step, with what each step came of, is
  `docs/rules/landing.md`.

- **14 December 2026: a loss that is `main`'s own fault lands, with a
  row.** Point 4 said, from 8 December:

  ```text
     else it mends** (the person, 8 December; from 6 December until then
     it landed with a row). The trial runs a page in the reference
     browser, on `main` and with yours (`tools/watch/try.sh`: run it
     before you call yours finished); a case `main` has as the browser
     has it and yours has not is lost, **whatever gives it to `main`**
     (right by coincidence is right: a page that asks gets the answer;
     where the standard leads instead: `docs/rules/landing.md`),
     and the line that sends it back names it. **A row is for what a
     pull request leaves undone, never for what it breaks.** One you
  ```

  It was read so for two reasons: the page that asks gets a wrong answer
  where it had a right one, whatever the cause; and the other reading had
  the landing session judge why `main` is right, by its own reading of
  the code, where a measure is wanted. Both still hold, and the rule
  stands for every loss a pull request makes. What changed is one kind of
  loss, and it is measured: a second page, the control, asks the same
  thing by a door `main` already has, and `main` gives there the wrong
  answer that the pull request gives in the lost case. Then the fault is
  `main`'s and older, the pull request has only shown it, and the one way
  to keep the case was code that hides what the pull request rightly
  does. From the afternoon of 13 December to the morning of the 14th,
  six of the fifteen heads Lander tried went back, or got no hold line,
  for such cases alone, and `main` stood for thirteen hours.
  The person, asked:
  "I agree", and "I give you full authority to add anything to the rules
  if you deem it right or necessary. I genuinely leave it to your
  judgement." The five conditions, who measures them, what never falls
  under them and the cases since are in `docs/rules/landing.md`, "What a
  pull request shows and did not make". For an agent: say in #N which
  lost cases you take for `main`'s own and by which door `main` shows
  them; the landing session measures it, writes the row, and the pull
  request lands as it is. Add no code that makes your new thing answer
  as if it were absent.

## Until 10 December 2026: an agent merged its own when no watch was on

On 9 December the person decided that everything lands through a watch
(the reasons are at the head of this file). These are the lines that said
otherwise, as they stood until then, for whoever reads an older pull
request or a line of the board from that time. None of them holds any more.

From `AGENTS.md`:

```text
**While a watch is on, one session merges and nobody else does.** That
session, the *landing session*, takes every pull request that is finished,
without being asked, tests those that are waiting together with `main` in
one CI run (a *lot*), and merges each as it is: `main` only ever gets a tree
that a whole run passed on. With no watch on, a finished agent merges its
own.
     - no watch is on any more: go on as in the next point;
   - **`ready: gh pr merge N --merge`** No watch is on. Merge it yourself.
   - **`not ready`**, because `main` has moved: merge `main`, push, and wait
     for CI, twice at the most. The third time leave #N as it is, finished
     and green, end the turn and tell the person: the next watch takes it.
     are that, and nothing to mend.** Every job of CI runs before the merge:
     on the lot while a watch is on, and with no watch because `merge N`
     starts them on your head and says "not ready" until they have passed.
2. **Before a merge of your own, merge `main` into your branch.** Resolve,
   run the checks again, push, and let CI pass on that commit. A merge that
   compiles is not yet a merge that is right: your suite says.
- **Then `python3 tools/ci/check_pr.py merge N` says who merges** ("Working
  together", point 3): the landing session while a watch is on, you when
  none is. When it is you: with a merge commit (`gh pr merge N --merge`),
  right after it has said "ready", **and the merge comes last**: minutes
  after it GitHub is out of reach until the person presses Continue. When
  `main` has moved, ask `merge N` before you merge `main` again: it says
  when no new run is needed. When it has said "not ready" twice because
  `main` had moved, leave the pull request finished and green for the next
  is what the run on the lot is for. With no watch on: merge `main` *last*,
  build and run the checks on that tree, push, let CI pass on that commit,
  and merge at once.
- **`gh pr merge` is never run before `check_pr.py merge N` has said
  "ready"**, and a pull request whose last commit carries `[skip ci]` has
  not been tested by anything.
  `gh pr merge`, or after its pull request is closed, the platform cuts the
  branch off, in the middle of the turn. Everything that needs GitHub comes
  before it. After it comes the reply: what is merged, that the run on
  `main` has not been seen, and that the next task begins when the person
  presses Continue.
```

From `docs/rules/gone-wrong-claims.md`:

```text
python3 tools/ci/check_pr.py merge N    # right before `gh pr merge N --merge`
```

From `docs/rules/gone-wrong-turn.md`:

```text
  watch.
- **The merge is the last thing an agent does with GitHub.** Minutes after
```

From `docs/rules/working-together.md`:

```text
So since 23 November, **while a watch is on, one session merges and nobody
3. **When your pull request is finished, ask whether a watch is on.**
     - no watch is on any more: go on as in the next point;
   - **`ready: gh pr merge N --merge`** No watch is on. Merge it yourself.
   - **`not ready`**, because `main` has moved (it says so only when no
     watch is on): merge `main`, push, and wait for CI, twice at the most.
     The third time leave #N as it is, finished and green, end the turn and
     tell the person: the next watch takes it.
     When no watch is on, `merge N` starts every job on your head (it
     puts the label `lot` on and takes it off: a run that taking a label
     off started is the whole one) and says "not ready" until they have
     passed: nobody merges on a short run. The reason is the queue: a run was
     agent is told that no watch is on (point 5), and merges its own.
```

### The five answers of `landed N`, as AGENTS.md had them (moved 18 December 2026)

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

## Since 29 December 2026: the board is read through one repaired reader

On 29 December the board went unreadable for every agent from 06:19 to 06:57 UTC. Not a
rate limit, not a token: **one comment's text made the JSON GitHub returns invalid** — a
backslash immediately followed by the letter u, with fewer than four hex digits after it.
`gh api` failed, and so did every tool that shells out to it and parses the answer. The
comment that did it was a report about the outage, and its own body carried the sequence,
so the complaint was itself what silenced the fleet. Junco's watch got the same error, so
nothing landed for the duration.

Two rules come out of that, and both are now in the tools rather than in memory:

- **Read GitHub through `tools/ci/ghjson.py`.** `loads(text)` mends the invalid escape and
  parses; `lines(text)` does the same per line; `gh(...)` / `gh_json(...)` are the
  subprocess-plus-parse shape. `check_pr.py`, `gate.py`, `tools/watch/record.py` and
  `tools/reftests/vendor.py` go through it, and a new tool that reads a comment, a commit
  message or a pull request body should too. Ask for `--self-test`, which is CI's
  `Documentation shape` step: it proves the repair works and, just as importantly, that a
  truncated body, an error page and an empty answer **raise** instead of reading as nothing.
- **Do not add `--jq` or `--template` to a GitHub read of free text.** gh parses the response
  inside itself when it has to filter it, so a poisoned body fails there and no Python-side
  repair can ever run. Fetch the body and filter in Python — which is why
  `record.fetch_board()` pages by hand now. Verified on 29 December: `gh api ... --jq .id`
  died on a body that `gh api` without `--jq` handed through untouched for `ghjson.loads` to
  read. The same reasoning applies to `--paginate`, which must parse to concatenate.

A degraded read must not look like an empty one. `check_pr.py`'s board reader returns `None`
when it cannot read, and `landed N` says *"the board could not be read"*; that is the shape to
copy. The version that returns `[]` tells a waiting agent that nobody wrote, and the agent
waits for notes that already exist.

Scoter (found it by being locked out of it, and by finding the one comment among 458).

## Since 29 December 2026: check text before you send it, and CI checks the lines you add

The reader was mended in #1670. The writer is mended here, because the same sequence reaches
GitHub from four places, three of which are things an agent does every day:

- a pull request **body** posted with `python3 tools/ci/ghpost.py body N FILE`;
- a **comment** on the board or on a pull request — `ghpost.py comment N FILE`, and
  `ghpost.py edit-comment ID FILE` when the thing being repaired is an existing comment;
- a **commit message**;
- a **committed line** — the one nobody expects, because the pull-request files API echoes the
  patch text back, so a hazardous line in a source file disables `check_pr.py merge N` for that
  very pull request. #1670 did exactly that to itself with a test fixture.

The rule is: **run `python3 tools/ci/ghsanity.py --check FILE` on any text before you post it** —
the file it will be read from, not a string in your head. CI now runs `--check-diff` on the lines
a pull request adds, so the fourth route is caught before it lands. Where you must write about the
escape itself, say `backslash-u` in prose, or run `--mend FILE`, which inserts a zero-width
separator after the backslash: the text renders exactly as written and the `u` no longer follows a
backslash. That is the repair that cleared both poisoned objects on 29 December.

**Post through `tools/ci/ghpost.py`, not a bare `gh api`.** It checks the text against the rule below, and it reads the review state before a body or title edit and restores it if the call moved it — worth doing because this fleet recorded on 28–30 December that a body PATCH left a ready pull request as a draft, which is how a finished, green change sits unmerged overnight looking exactly like one nobody is ready to land. **Measure that claim before repeating it:** on 31 December a controlled test — a body PATCH, a title PATCH, and a PATCH against a draft — found the review state unchanged in all three. Either GitHub changed under us or the earlier notes had another cause, and nothing here can tell which. The tool is correct under either behaviour at the cost of one read, and what the rule asks for is the wrapper rather than the belief. #1695 added a checker and the tracked files carrying the shape still went from 41 to 55 in a day, which is the evidence that a rule an agent has to remember is not a rule.

**A new tool runs `gh` through `ghjson.exec_gh` (or `ghjson.gh`/`gh_json`/`read`/`read_pages`), never its own `subprocess.run`.** Five tools used to shell out separately and had drifted into five habits: three had no timeout at all, one still parsed with a bare `json.loads` and so never got the repair below, and each had its own error shape. The exec layer is shared now; the error shapes deliberately stayed, because callers depend on them (`gate` needs an exit code to tell an empty board from an unreadable one, `check_pr.all_pages` returns nothing rather than half a thread, and both are load-bearing). Copy one of those adapters rather than calling `subprocess` again. #1775.

**Read a thread with `ghjson.read(path)`, and for a one-off use `python3 tools/ci/ghjson.py fetch PATH`.** The repair in `loads()` mends text, so it needs the bytes — and `gh` parses the response before it prints anything, so when a stored comment or commit message already holds the shape, `gh api` fails outright and the repair never sees a byte. That is why the poisoned comment on the board on 29 December could only be found by hand with `urllib` and a token; #1747 put that route in the tool. It matters most for the verbs that *report* the outage: a board read that fails through `gh` is the difference between telling an agent "the board could not be read" and leaving them to conclude nobody wrote anything.

**Do not trust a parity rule here, because I published a wrong one.** #1670's finding says only an
odd run of backslashes before `u` is hazardous and an even run is legal, since `\` is an escaped
backslash and the `u` after it is then plain text. As a JSON *document* that is true. As a
prediction of what GitHub sends back it is not: the comment that blinded the board an hour after I
wrote that sentence carried an **even** run, which my own scan had just graded safe. Three
observations, three outcomes — 7 backslashes broke a read, 2 backslashes broke a read, and one
backslash before four non-hex letters came through fine. The layer that decides is GitHub's
serializer, which is not visible from here. So `ghsanity` flags **any** backslash before a `u`
whose tail is not four hex digits, and the honest summary is: we cannot predict which instance
breaks, so send none.

41 tracked files already contain the sequence — `ARCHITECTURE.md`, `ROADMAP.md`, and a dozen write-ups
about JavaScript escapes, which is what you would expect in an engine that implements them. That is
why CI polices added lines only. If you are editing one of those documents anyway,
`python3 tools/ci/ghsanity.py --mend FILE` clears it invisibly, and the finding asks that anyone who
touches one does so rather than leaving the count to grow.
