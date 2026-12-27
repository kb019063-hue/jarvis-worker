# The WPT listing is measured at one wall clock and read at two

`tests/wpt/expected-failures.txt` is one file and two runs read it. `make wpt`
gives a test file sixty seconds and writes the listing from what that reports;
`make asan-wpt` gives the same copy six hundred, because a sanitizer build is
slow and a lane that failed for the build's speed would say nothing about the
engine. The clock changes what a page reports, not whether it passes: a page
whose first `promise_test` never settles spends the whole of its limit inside
that one test, and the harness's own limit is multiplied by the same number, so
at six hundred seconds it never reaches the neighbours that the sixty-second run
names. CI measured the difference on the lot of 27 December 2026 (run
52094253278): **12,486 subtests named where Release names 12,630**, and
**59 lines of `dom/events` unnamed** — 36 of them across the four
`webkit-*-event.html` files, 17 across seven files of `dom/events/scrolling/`,
and `handler-count.html`, `Event-dispatch-on-disabled-elements.html` and
`focus-event-document-move.html` between them. Those lines are true of `make wpt`
and unknowable to the other lane, which is the worst shape a check can have: it
is right and it fails.

**What this pull request did** is bound it. The runner now takes
`--max-absent-listing N` and fails when more than `N` listed lines go unnamed,
with `N` of 0 — not one — for `make wpt`, and `make asan-wpt` runs with the
number its own clock was measured at plus room for a machine's spread;
`--absent-listing-ok` stays as the spelling of "say them, do not fail" for
whoever is exploring a lane's clock, and `absent_verdict` is a function so that
`run_wpt.py --self-test` holds all four answers (0, within, over, and free). The
bound is in the `Makefile` beside `WPT_ASAN_FLOOR`, and
[`tests/wpt/README.md`](../wpt/README.md) says which lines it covers and the one
command that re-measures it.

**Still open:** the bound is a number somebody has to keep true, which is the
same trust `XML_FLOOR` and the two ASan floors already ask
(`docs/rules/files.md`, "The numbers are generated, not copied"). Three things
would not need keeping:

- **A line that says which clock it belongs to.** The fourth field of a listing
  line is a reason today; a marker there — `@600`, for a line only the slow lane
  can be asked about — would let each lane check its own part of the listing and
  neither would need a count. This is the durable fix, and it is a runner change
  and a pass over 562 rows, so it is not a follow-up to a bound.
- **Or one listing per lane**, `<suite>/expected-failures.txt` and
  `expected-failures-asan.txt`, the second holding the first plus what the slow
  clock cannot see. Cheaper to write, and it lets the two drift apart silently —
  which is how the `save-iframe-scroll-offset-when-display-none.html` lines came
  to be listed at all (Phase 1440).
- **Re-measuring the bound when a family lands.** Nothing does it now; a family
  whose pages start settling again leaves the bound too loose and nobody says so.
  It wants a line in the landing session's watch, or a `make` target that prints
  the unnamed lines of both clocks beside each other.

## Files

`tools/conformance/run_wpt.py` (the option, `absent_verdict`, and its five
`--self-test` checks), `Makefile` (`WPT_ASAN_ABSENT`, and `asan-wpt` asking for
it), `tests/wpt/README.md` (the lane's own paragraph).

## Described in

[`tests/wpt/README.md`](../wpt/README.md), under "How a test is run" — "Two
floors" and "The sanitizer lane is a second clock";
[Phase 1440](../phases/1440-the-dom-events-family-is-vendored-run-and-measured.md),
which found the 59 lines and shipped the unbounded `--absent-listing-ok` this
task bounds; [task 1440](1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md).

## Note

The clock, not the sanitizer, is what loses the names: this is reproducible
without a sanitizer build, and it should be measured that way before a bound is
moved. `tools/conformance/run_wpt.py --timeout 600 --max-absent-listing 0` on a
Release binary prints every line the slow clock cannot name. It loses *more*
lines than the sanitizer lane did on CI's runner on the same day, so a bound set
from one machine and not the other is a bound that will fail on the tighter one.
