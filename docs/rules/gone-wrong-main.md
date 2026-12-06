# What has gone wrong: `main`, and what CI takes

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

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
- **A test with a date written into it fails for everybody on the day the
  clock passes it.** `tools/watch/takeup_test.sh`, a test of the landing
  session's own tool, gave that tool a board whose comments were dated 4
  December 2026, 03:01 to 03:07 UTC, and the tool reads the board "since
  two days ago" by the clock. On 6 December at 03:04 the test began to
  fail (29 of 31), and with it "Documentation shape", which the rule on
  `main` asks for on every head commit: no pull request could be merged.
  It was found by chance and late. The watch's own pull request, #829,
  passed the job at 02:58 and was merged at 03:14; `main`'s own run on
  that merge ran it at 03:15 and failed; the landing session was still
  watching that run, saw it at 03:19, and merged #831 at 03:37 (the test
  says since when: `TAKEUP_SINCE`). With no watch on, every run of every
  agent would have failed there until the person called one. With the
  clock set to 03:03 that morning the test as it was passes, and at
  03:05 it fails. **Since then `tools/ci/clock_test.sh` runs every tool's
  own test that CI runs and that needs no build with the clock moved by
  400 days and 13 hours** (libfaketime), in "Documentation shape", and an
  agent runs it the same way (`CLOCK_TEST_ONLY=name` for one). The first
  time, at four offsets from 13 hours to 400 days, the 25 tests and
  checks all passed: this one was the only one. A test that fails there
  gives its tool the clock, a "now" or a "since", instead of a date
  that the real one will pass.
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
