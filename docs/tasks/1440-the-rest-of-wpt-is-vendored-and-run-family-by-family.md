# The rest of web-platform-tests is vendored and run family by family

`ROADMAP.md` wave 7 row 37 has been the same sentence since Phase 799: the copy
in `tests/wpt` is a set of families, each vendored, run, and listed one at a
time. Six are in — `dom/nodes`, `domparsing`, `encoding`, `css/css-flexbox` and
`css/css-grid` parsing, and the `html` global attributes — and **Phase 1440 added
the seventh, `dom/events`**: 201 files and the six support files some of them
load, 179 tests the runner takes, 860 subtests, **586 of which pass** — 569 as
Phase 1440 left them, five more once Phase 1498 could see a removed frame's
realm, and twelve more when Phase 1515 took the fully-active rule of the event
target's global. What the run
found and shipped is in
[the phase](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md)
and the rules behind two of its three fixes are in
[the finding](../findings/1440-an-event-listeners-options-are-converted-before-its-callback-is-looked-at.md);
the whole of what the family still wants is in `tests/wpt/README.md` under
"dom/events: 274 of 860", in thirteen words.

That is the shape a family takes when it lands: the vendored files under their
pinned commit, a `MANIFEST.txt` line per blob, every failing subtest a line of
`expected-failures.txt` with a word, and the word in the table beside it. A
family that lands with a score and no rows is not measured, because
`tools/conformance/run_wpt.py` fails on a subtest that fails and is not listed,
on a listed one that passes, and on a line that matched nothing — which is why
four of this family's lines are a `glob:` for a name the harness writes only when
it gets that far, and why four files of `dom/events/scrolling/` were vendored and
then taken **out of the tree**: a listing cannot hold a subtest that is sometimes
reported and sometimes not, nor one that fails on one branch's head and passes in
another's lot.

**Still open:** the next family, and the one after that. Two rules of the road.
Take a family no other open pull request has named in its `Files:` line — the
runner's `--filter` makes one family a day's work, and two agents who vendor the
same directory both write `MANIFEST.txt`. And expect the honest outcome to be a
table, not a passing family: `dom/events` has 274 failures, and 192 of them are
three things the engine does not have at all (a scroll that fires `scrollend`, an
input channel for `testdriver`, an animation timeline), which is why Phase 1440
shipped three real rules and wrote down the rest instead of pretending the score
was the point. Two of the fourteen words have since become rules that ship:
`not-fully-active-listeners` in Phase 1498 and Phase 1515, `body-handler-own-attribute`
not yet — and what that sequence is worth is that a word is a promise about where
the work is, so a family's listing goes down by rules and not by re-counting.

**What is left of `dom/events` that is a rule and not a missing subsystem** is
worth taking next, in the order Phase 1515 found them cheap: `cross-realm-handle-event`
(5, a `handleEvent` object from another realm), `incumbent-global-across-frames`
(4, the incumbent global across a `postMessage`), `window-event-semantics` (6,
`window.event` as the Window's own property), `body-handler-own-attribute`
(24, an event handler attribute that is the content attribute plus a reflect to the
window) and `is-trusted-not-an-own-accessor` (1). Each of those is `src/js/`
work with the tests already vendored; none needs a frame removed, and none of them
is a reason a `make wpt` floor moves. Then the next family that can be *fixed*
rather than only listed is probably a small one — `dom/abort`, the `hr` and
global-attribute pages, a `css` parsing subset —
because the families with many subtests each want one of the three subsystems
above. `README.md` says what WPT's whole catalog is: about 120,000 files, of
which this copy has 476. The row is not finishable by one agent, and that is not
what it asks for; it asks that each family that comes in be able to say why the
tests in it fail.

## Files

- `tools/conformance/run_wpt.py` — the runner, which reads the listing and owns
  the `Expectations` class that matches a subtest against it. Phase 1440 added one
  option to it, `--absent-listing-ok` (a lane run at a different wall clock cannot
  name every line), and Phase 1493 bounded that with `--max-absent-listing N`,
  which is what `make asan-wpt` now asks for
- `tests/wpt/**`, `tests/wpt/MANIFEST.txt`, `tests/wpt/expected-failures.txt`,
  `tests/wpt/README.md` — the copy, its hashes, its rows, its words
- `Makefile` (`WPT_FLOOR` 12,099 since Phase 1515, `WPT_ASAN_FLOOR` 12,000 and `WPT_ASAN_ABSENT` 120 since Phases 1440 and 1493: the plain run's count, the sanitizer lane's, and how many listing lines that lane's clock may not name), `README.md`'s scoreboard row,
  `docs/metrics.json`'s `wpt` entry
- `src/**` — whatever a family's first real defect turns out to be

## Described in

- `docs/phases/799-more-wpt-arrives-encoding-20-files.md` — how the first
  families went
- `docs/phases/1328-the-wpt-runner-runs-any-js.md` — how `.any.js` pages are made
- `docs/phases/1440-the-dom-events-family-is-vendored-run-and-measured.md` — the
  seventh family
- [Phase 1515](../phases/1515-a-listener-whose-global-is-not-fully-active-is-not-invoked.md)
  and [finding 1515](../findings/1515-a-listener-is-skipped-for-its-targets-global-and-not-for-its-dispatch.md)
  — the family's first word to leave the list because the engine learned the rule
- [Task 1493](1493-the-wpt-listing-is-measured-at-one-wall-clock-and-read-at-two.md)
  — the two clocks one listing is read at, and the bound on the slower one
- `docs/findings/647-the-wpt-runner-that-reported-nothing-and-a-failing-suite-nobody-ran.md`
  — why a runner has to prove it ran
- `docs/findings/749-a-copy-of-some-tests-older-than-the-tests-themselves.md` and
  `docs/tasks/1357-a-vendored-copy-of-the-tests-can-be-older-than-the-standard.md`
  — why the pin is verified, and what a stale copy costs

## Note

The whole of WPT takes days to run and more days to triage. A phase that takes
one family and says honestly why each test in it fails is worth more than a
score.
