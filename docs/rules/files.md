# The files every pull request changes, and the numbers that are generated

This is the section of `AGENTS.md` as it stood on 30 November 2026, line for
line: the rule with what happened to bring it about. The rule itself, in a
sentence or two, is in `AGENTS.md` under the same heading, and that is the
one to follow where the two differ: this file is why. `docs/rules/README.md`
says how a new entry is added.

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

A new source file goes into `SRCS` in the Makefile, and `make check-srcs` is what
means it. The engine's objects come from one hand-maintained block (`SRCS = src/...
\` and its continuation lines), and for as long as this repository had 142 files under
`src/` nothing compared that list with the directory — not `AGENTS.md`, not `docs/rules/`,
not any `make check-*`, not CI. Both ways the fault is silent and expensive: a file in
`src/` and not in the list compiles for whoever wrote it, because their own tests link it
in, and does nothing in anyone else's binary; and six names lost from the block, which is
what `git checkout <older-commit> -- Makefile` during a conflict resolution does without
saying anything, fail at the linker with undefined symbols that name no file and point at
nothing near the list (CI lot 52141293196). `tools/ci/check_srcs.py` reports `NOT BUILT`,
`NOT ON DISK` and `LISTED TWICE`, and it is the second step of the build job so the answer
comes before the objects do. A source with a rule of its own (`src/main.cpp`, whose object
line names it) is built and is not a finding; a commented-out mention is not. Six names
lost from the real Makefile is the self-test's worst case, and the guard prints all six.

A number without a marker is history — a phase write-up quoting the figure of
its own day — and history is left alone. `ARCHITECTURE.md` and `AUDIT.md` are
frozen append targets, so their rows are not marked either.

Three numbers are still a person's to correct, and `docs/metrics.json` says
why: `XML_FLOOR`, whose corpus is downloaded on first use, and the two ASan
floors, which are the same scores under sanitizers and are written by `make
asan`.

## Since 30 November 2026

- **30 November 2026: a row at the very end of the table, and a file
  without its last newline.** #638 found its task itself, so its row had
  no row to go under, and it put it at the end of the table: an empty row,
  the row, an empty row, written by a tool that put no newline after the
  last line. Every check passed. The next pull request to add a row there
  would have changed that last line too, and two such pull requests meet.
  The landing session's `check_rows.py --write` now puts the newline back,
  and point 4 says where a row from no task goes: under a row it is akin
  to.

### The derived marker's story, as AGENTS.md had it (moved 18 December 2026)

It is tempting to replace
that marker with the count you just measured -- it reads like a gap being
filled -- but the number is stale the moment another pull request adds a suite,
and the ledger is then claiming a measurement nobody made. Phase 884 did this
and the tree had already moved from 855 to 874 by the time it landed.

- **28 December 2026: a row that no pull request may strike.** Rows 118 and
  121 have said in their own files since 10 and 11 December that their strike
  "waits for room" in `AGENTS.md`, which was then over its budget. On 28
  December it was not — and they still could not be struck. A row is struck by
  the pull request that lands its work, in that pull request's own number:
  #609 replaced `608` with `609` through the whole file and rewrote two other
  tasks' rows, and `check_pr.py` has refused a row that does not name the
  change's phase ever since. The rule is right, and it has this cost: work that
  lands under one number, or whose strike was impossible when it landed, leaves
  a row that no later pull request may correct. An agent's first hour on that
  day went to four rows the tree had already finished — 120, 121, 117 and 113 —
  and seven more were found by checking, eleven in all of 151.

  So a pull request that takes no phase and no finding may strike such a row,
  and the strike has to be the only change to it: the title in `~~`, then
  `**Done in Phases N**` with links to the write-ups, every phase named being
  one `main` has. `struck_only` takes the marks off, takes the marker and the
  links it brought away, and asks whether the row is `main`'s word for word;
  anything else is another task's row and is refused as before. The tool is
  the rule here, as with the row a replaced number rewrites: the landing
  session reads a diff, and 151 rows of it are more than a reading catches.
