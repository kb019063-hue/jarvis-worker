# What "done" means

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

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
- **`gh pr edit` changes nothing in the sandboxes: look at the title
  after you changed it.** With the gh that is there (2.23.0), `gh pr edit
  N --title ...` and `gh pr edit N --body-file FILE` end with a line about
  Projects (classic) and exit 1. On 3 December 2026 #670 was made ready
  three times with `WIP:` still in its title, at 02:42 (undone by its
  agent a minute later), 04:03 and 04:52 UTC, and the third time its agent
  wrote "WIP: is off the title and the pull request is ready"; #682 was
  made ready under `WIP:` seven minutes later. Under `WIP:` a pull request is finished to no tool, and one that
  is ready as well is made a draft again by the landing session. The
  command is `gh api -X PATCH "repos/{owner}/{repo}/pulls/N" -f
  title='...'` (`merge N` prints it whole), and `gh pr view N --json
  title,isDraft` shows whether it took. That night a watch was on, and
  the landing session took the `WIP:` off both. With no watch on, each
  would have stood under `WIP:`, finished, and in no list.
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
- **The two checks of "Documentation shape" run in the sandbox, in a
  second.** On 1 December 2026 #653 was finished at 21:27 UTC: pushed,
  `WIP:` off, made ready, in half a minute. Its suite's file had six
  `TEST(` and four `#include` lines, which `tests/suites/README.md` forbids
  and `make test` does not mind: every `TEST` puts itself into the list.
  "Documentation shape" failed on it at 21:32. No watch was on, nothing
  came from its agent after that, neither a push nor a comment, and the
  pull request stood finished and red for 25 hours, until the next watch
  read it and sent it back. The list of checks named the `make` targets, and neither
  `python3 tools/ci/check_suites.py` nor
  `python3 tools/ci/check_docs.py --base origin/main`. AGENTS.md names them
  now, and `python3 tools/ci/check_pr.py merge N` runs them itself, on the tree the
  merge would make, whenever no run on the head has ended yet: asked right
  after the last push, it says in a quarter of a minute what CI says in
  five. (Not while a run is going in which "Documentation shape" has
  passed: `merge 659` ran them once more on 3 December, nine minutes after
  that job had passed on its head for the second time.)

  It happened again on 3 December: #673's suite had eight `TEST(`. It was
  pushed at 02:21:22 UTC and made ready at 02:21:40, and "Documentation
  shape" failed at 02:21:51. Its agent was there, and pushed one `TEST` at
  02:24:35. So the compiler says it now, to everyone who builds a suite:
  the second `TEST` in a file of `tests/suites/` is an error,
  `redefinition of 'struct
  ...::a_file_of_tests_suites_is_ONE_TEST__two_suites_are_two_files'`
  (the end of `tests/test_suite.cpp`).
- **What the landing session refuses, `merge N` says first.** #673 came
  back with one `TEST` and a new task's file, `docs/tasks/form-submission.md`.
  A file added there is called by the pull request's number
  (`docs/tasks/673-...`, "Before starting", point 5), and the landing
  session takes no pull request that adds another (#393, 25 November).
  `merge 673` said nothing of the name, so the agent heard it as the second
  thing it was sent back for. `claim N` and `merge N` say it now, with the
  `git mv` that mends it. A claim whose line ends were written out as the
  two characters `\n` (#673's first text: one line, read as no claim) is
  told that, and not that it has no `Files:` line.
