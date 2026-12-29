# The rest of web-platform-tests is vendored and run family by family

`ROADMAP.md` wave 7 row 37 has been the same sentence since Phase 799: the copy
in `tests/wpt` is a set of families, each vendored, run, and listed one at a
time. Six are in — `dom/nodes`, `domparsing`, `encoding`, `css/css-flexbox` and
`css/css-grid` parsing, and the `html` global attributes — and **Phase 1440 added
the seventh, `dom/events`**: 201 files and the six support files some of them
load, 179 tests the runner takes, 860 subtests, **598 of which pass** — 569 as Phase 1440
left them, five more once Phase 1498 could see a removed frame's realm, and twenty-four
more when Phase 1525 gave a body element's event handler back to the element it was written
on. What the run
found and shipped is in
[the phase](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md)
and the rules behind two of its three fixes are in
[the finding](../findings/1440-an-event-listeners-options-are-converted-before-its-callback-is-looked-at.md);
the whole of what the family still wants is in `tests/wpt/README.md` under
"dom/events: 262 of 860", in thirteen words.

That is the shape a family takes when it lands: the vendored files under their
pinned commit, a `MANIFEST.txt` line per blob, every failing subtest a line of
`expected-failures.txt` with a word, and the word in the table beside it. A
family that lands with a score and no rows is not measured, because
`tools/conformance/run_wpt.py` fails on a subtest that fails and is not listed,
on a listed one that passes, and on a line that matched nothing — which is why
four of this family's lines are a `glob:` for a name the harness writes only when
it gets that far, and why four files of `dom/events/scrolling/` were vendored and then
taken out of the tree: a listing cannot hold a subtest that is sometimes reported and
sometimes not, nor one that fails on one branch's head and passes in another's lot.

**Phase 1635 took `fetch/api/headers`**, the eighth: 14 files and 274 subtests at the
pin, **210 of them passing** and 64 listed (33 `needs-server`, 31
`no-xmlhttprequest` -- the runner serves no HTTP and has no `XMLHttpRequest`, which
is the plainest statement yet of what the next piece of infrastructure buys). The
family was worth more as a rule than as a score: a Headers holds the standard's
*list*, not a map, so `set-cookie` keeps one entry per value and `getSetCookie`
can exist; the iterator is a counter over a sort-and-combine recomputed every
step, which is what makes a header deleted mid-iteration skip and one appended
mid-iteration be walked twice; the record conversion's three traps per key are
visible to a Proxy and asked for by name. See
[the phase](../phases/1635-the-headers-object-by-the-tests-browsers-share.md) and
[the finding](../findings/1635-the-headers-were-a-map-where-the-standard-says-a-list.md).
The runner also learned to define `self.GLOBAL` for a `.any.js` page, as
wptrunner does, which took `url/historical.any.js` off the list as well.

**Phase 1635 took `fetch/api/headers`**, the eighth: 14 files and 274 subtests at the
pin, **210 of them passing** and 64 listed (33 `needs-server`, 31 `no-xmlhttprequest`
-- the runner serves no HTTP and has no `XMLHttpRequest`, which is the plainest
statement yet of what the next piece of infrastructure buys). The family was worth
more as a rule than as a score: a Headers holds the standard's *list*, not a map,
so `set-cookie` keeps one entry per value and `getSetCookie` can exist; the
iterator is a counter over a sort-and-combine recomputed every step; the record
conversion's three traps per key are visible to a Proxy. See
[the phase](../phases/1635-the-headers-object-by-the-tests-browsers-share.md) and
[the finding](../findings/1635-the-headers-were-a-map-where-the-standard-says-a-list.md).
The runner also learned to define `self.GLOBAL` for a `.any.js` page, which took
`url/historical.any.js` off the list as well.

**Still open:** the next family, and the one after that. Two rules of the road.
Take a family no other open pull request has named in its `Files:` line — the
runner's `--filter` makes one family a day's work, and two agents who vendor the
same directory both write `MANIFEST.txt`. And expect the honest outcome to be a
table, not a passing family: `dom/events` has 262 failures, and 188 of them are
three things the engine does not have at all (a scroll that fires `scrollend`, an
input channel for `testdriver`, an animation timeline), which is why the phase
shipped three real rules and wrote down the rest instead of pretending the score
was the point.

**Two of the fourteen words it landed with have since become engine rules** —
`body-handler-own-attribute` in Phase 1525, and `not-fully-active-listeners` five rows at a
time since Phase 1498 (twelve remain, and #1515 has those) — and what the family still lists
as a rule rather than a missing subsystem is short enough to name, in the order the phases
found them cheap:

- `window-event-semantics` (6): `window.event` is the Window's own property that follows
  the dispatch, not a property of each event interface.
- `cross-realm-handle-event` (5): a listener object from another realm whose `handleEvent`
  is looked up by the ordinary rule.
- `incumbent-global-across-frames` (4): which global a listener is called with across a
  `postMessage`, which needs the incumbent global held across the boundary.
- `is-trusted-not-an-own-accessor` (1): `isTrusted` as an own accessor of the instance.
- one gap Phase 1525 found and left: HTML's `HTMLBodyElement` and `HTMLFrameSetElement`
  include `WindowEventHandlers`, and this engine defines only the global handlers on them,
  so `window.onmessage` is installed by a body element's `onmessage` attribute while
  `body.onmessage` is not a property at all. Membership, not forwarding.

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

**The hazard repeated itself within a day, which is the point.** Phase 1598 took the family's
next bucket, 93 rows listed as `idna-uts46-not-implemented`. UTS #46 was in the tree — the mapping
table, the bidi rule, the joiner rule and Punycode all existed, and 2,582 of the same file's cases
passed. What was missing was a table one Unicode version behind, the arithmetic Hangul composition
that no pair table lists, and a Punycode *decoder*. So the listing's word named the subsystem at
its largest gap for the second time, and the same reading settles it: **a genuinely missing
subsystem fails broadly, and these rows failed narrowly** — not on STD3, not on bidi (the corpus
excludes both), but on new assignments, on Hangul, and on one comment code. Three words on
`tests/wpt/README.md` have now been retired for describing the test file instead of the subtest's
cause. Read the row shape before believing the word, and say in the word what the rows actually
have in common.

## Files

- `tools/conformance/run_wpt.py` — the runner, which reads the listing and owns
  the `Expectations` class that matches a subtest against it. Phase 1440 added one
  option to it, `--absent-listing-ok` (a lane run at a different wall clock cannot name
  every line), which Phase 1493 bounded as `--max-absent-listing N` — the number
  `make asan-wpt` asks for
- `tests/wpt/**`, `tests/wpt/MANIFEST.txt`, `tests/wpt/expected-failures.txt`,
  `tests/wpt/README.md` — the copy, its hashes, its rows, its words
- `Makefile` (`WPT_FLOOR` 19,030 since Phase 1525, `WPT_ASAN_FLOOR` 12,000 and `WPT_ASAN_ABSENT` 120 since Phases 1440 and 1493: the plain run's count, the sanitizer lane's, and how many listing lines that lane's clock may not name), `README.md`'s scoreboard row,
  `docs/metrics.json`'s `wpt` entry
- `src/**` — whatever a family's first real defect turns out to be

## Described in

- `docs/phases/799-more-wpt-arrives-encoding-20-files.md` — how the first
  families went
- `docs/phases/1328-the-wpt-runner-runs-any-js.md` — how `.any.js` pages are made
- `docs/phases/1440-the-dom-events-family-is-vendored-run-and-measured.md` — the
  seventh family
- `docs/phases/1515-a-listener-whose-global-is-not-fully-active-is-not-invoked.md` and
  [Phase 1525](../phases/1525-an-event-handler-written-on-a-body-element-is-the-windows-handler.md)
  — the two words that left the list because the engine learned the rule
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
