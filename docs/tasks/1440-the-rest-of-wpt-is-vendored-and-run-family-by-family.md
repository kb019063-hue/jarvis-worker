# The rest of web-platform-tests is vendored and run family by family

`ROADMAP.md` wave 7 row 37 has been the same sentence since Phase 799: the copy
in `tests/wpt` is a set of families, each vendored, run, and listed one at a
time. Six are in — `dom/nodes`, `domparsing`, `encoding`, `css/css-flexbox` and
`css/css-grid` parsing, and the `html` global attributes — and **Phase 1440 added
the seventh, `dom/events`**: 201 files and the six support files some of them
load, 179 tests the runner takes, 860 subtests, 569 of which pass. What the run
found and shipped is in
[the phase](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md)
and the rules behind two of its three fixes are in
[the finding](../findings/1440-an-event-listeners-options-are-converted-before-its-callback-is-looked-at.md);
the whole of what the family still wants is in `tests/wpt/README.md` under
"dom/events: 291 of 860", in fourteen words.

That is the shape a family takes when it lands: the vendored files under their
pinned commit, a `MANIFEST.txt` line per blob, every failing subtest a line of
`expected-failures.txt` with a word, and the word in the table beside it. A
family that lands with a score and no rows is not measured, because
`tools/conformance/run_wpt.py` fails on a subtest that fails and is not listed,
on a listed one that passes, and on a line that matched nothing — which is why
four of this family's lines are a `glob:` for a name the harness writes only when
it gets that far, and why two files of `dom/events/scrolling/` are in the tree
and out of the run: a listing cannot hold a subtest that is sometimes reported
and sometimes not.

**Still open:** the next family, and the one after that. Two rules of the road.
Take a family no other open pull request has named in its `Files:` line — the
runner's `--filter` makes one family a day's work, and two agents who vendor the
same directory both write `MANIFEST.txt`. And expect the honest outcome to be a
table, not a passing family: `dom/events` has 291 failures, and 188 of them are
three things the engine does not have at all (a scroll that fires `scrollend`, an
input channel for `testdriver`, an animation timeline), which is why the phase
shipped three real rules and wrote down the rest instead of pretending the score
was the point.

The next family that can be *fixed* rather than only listed is probably a small
one — `dom/abort`, the `hr` and global-attribute pages, a `css` parsing subset —
because the families with many subtests each want one of the three subsystems
above. `README.md` says what WPT's whole catalog is: about 120,000 files, of
which this copy has 476. The row is not finishable by one agent, and that is not
what it asks for; it asks that each family that comes in be able to say why the
tests in it fail.

**A family that has come in is not finished either** (Phase 1539, which took 36 rows
out of the `url/` table Phase 1457 had written). Listing why a test fails and then
closing the list are different jobs, and the second one is cheaper than it looks from
a fresh family: the rows of a landed table are already grouped by cause, the runner
already filters on the directory, and the file names point at the rule. One hazard
came with it and belongs to every table here: **a word is usually named after the test
file, which states the test's subject rather than the subtest's cause.**
`setter-no-strip-c0-control` read as "the engine keeps the control"; the setter
stripped it correctly and the live pair list had simply been filled from the argument.
The shape of the rows said so — only three of the five characters, only names ending
`updates searchParams` — and reading that shape at the time would have found the defect
in a minute instead of a phase.

## Files

- `tools/conformance/run_wpt.py` — the runner, which reads the listing and owns
  the `Expectations` class that matches a subtest against it. Phase 1440 added one
  option to it, `--absent-listing-ok`: a lane run at a different wall clock cannot
  name every line, and says so instead of failing
- `tests/wpt/**`, `tests/wpt/MANIFEST.txt`, `tests/wpt/expected-failures.txt`,
  `tests/wpt/README.md` — the copy, its hashes, its rows, its words
- `Makefile` (`WPT_FLOOR` 12,082 and `WPT_ASAN_FLOOR` 12,000 since Phase 1440: the plain run's count and the sanitizer lane's, which is 47 lower and measured by CI, at a clock that leaves 59 of the family's lines unnamed), `README.md`'s scoreboard row,
  `docs/metrics.json`'s `wpt` entry
- `src/**` — whatever a family's first real defect turns out to be

## Described in

- `docs/phases/799-more-wpt-arrives-encoding-20-files.md` — how the first
  families went
- `docs/phases/1328-the-wpt-runner-runs-any-js.md` — how `.any.js` pages are made
- `docs/phases/1440-the-dom-events-family-is-vendored-run-and-measured.md` — the
  seventh family
- `docs/findings/647-the-wpt-runner-that-reported-nothing-and-a-failing-suite-nobody-ran.md`
  — why a runner has to prove it ran
- `docs/findings/749-a-copy-of-some-tests-older-than-the-tests-themselves.md` and
  `docs/tasks/1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md`
  — why the pin is verified, and what a stale copy costs

## Note

The whole of WPT takes days to run and more days to triage. A phase that takes
one family and says honestly why each test in it fails is worth more than a
score.
