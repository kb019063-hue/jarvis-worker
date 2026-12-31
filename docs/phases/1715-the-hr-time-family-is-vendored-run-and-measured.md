# Phase 1715: the `hr-time` family is vendored, run and measured

The ninth family of `tests/wpt` (task [1440](../tasks/1440-the-rest-of-wpt-is-vendored-and-run-family-by-family.md),
"the next family, and the one after that"): `hr-time/`, the tests browsers share
for `performance.now()`, a time origin, and what a clock may reveal. Taken at the
pin the copy already stands on — `web-platform-tests/wpt`
`9af3c02fff5c848c059e5377c911b5480f4da2b1` (28 December 2026) — so the pin did not
move and no file vendored before this phase changed a byte.

## What was vendored, and what was not

Twelve files, each checked against its Git blob id before it is written and
after: `git hash-object` of the copy on disk is the id upstream has, all twelve,
so `verify_copy()` has nothing to complain about and the manifest records no
exception. The manifest goes from 625 rows to 637.

| file | what it asks |
| :--- | :--- |
| `basic.any.js` | 5 tests: `self.performance` is an object, `now()` is a function returning a number, positive, never going backwards, and moving with `Date.now()` across a 2 s `step_timeout` |
| `monotonic-clock.any.js` | 2 tests: the same positivity and monotonicity, without the clock comparison |
| `timeOrigin.html` | 3 tests: `timeOrigin` is near `Date.now()`, and a worker's `timeOrigin` is later than its window's and close to it |
| `performance-tojson.html` | 1 test: `performance.toJSON()` mirrors `performance` itself — the `timeOrigin`, the 21 `timing` timestamps and the `navigation` pair, each also through the sub-object's own `toJSON()` |
| `test_cross_frame_start.html` | 5 tests: an `<iframe>`'s `performance.now()` rides its own base a second away from the parent's, and `performance.timing.navigationStart` says when each document began |
| `timing-attack.html` + `resources/timing-attack.js` | 1 test: consecutive `performance.now()` readings differ by nothing or by at least 100 µs, and `self.crossOriginIsolated` says which clock the page is entitled to |
| `clamped-time-origin.html` + `resources/clamped-time-origin.js` | 1 test: 49 blob workers in a row, whose `timeOrigin` must each land on the clamped grid |
| `idlharness.any.js` | the IDL of `Performance`, `PerformanceTiming`, `PerformanceNavigation` and `EventTimestamp`, parsed and asserted |
| `resources/now_frame.html` | the 277-byte document the frame test navigates its `<iframe>` to |
| `window-worker-timeOrigin.window.js` | a blob worker's `timeOrigin` and `now()` against the window's |

Left upstream, with the reason said here rather than listed in
`expected-failures.txt`:

| file | why it is not here |
| :--- | :--- |
| `META.yml`, `WEB_FEATURES.yml` | wptrunner's own configuration, not a test |
| `unload-manual.html` | a manual test: it asks a person to watch a console, so it reports no subtest to pass or to list |
| `navigation-start-post-before-unload.html` | it needs a `beforeunload` handler that busy-waits three seconds across a real navigation *and* `performance.getEntriesByType('navigation')`, which the engine does not bind; its one row would name two features at once, and `fetchStart` is not a value this clock has |
| the 8 `.https.html` files and the 6 `.headers` beside them | a secure context, which `make wpt` has no origin for, and for six of them `Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy` response headers the runner serves no channel for: `cross-origin-isolated-timing-attack`, `…-frames`, `cross-origin-isolated-audioworklet-timing-attack`, `clamped-time-origin-isolated`, `raf-coarsened-time`, `audioworklet-cross-origin-isolated`, and the two `audioworklet` files that need an AudioWorklet this engine does not have |
| the other 10 files under `hr-time/resources/` | they belong to the tests above: the two `audioworklet-*` processors, `unload-a/b/c.html` and `unload.js`, `post.html`, `report-time-resolution.html` and its headers |

`window-worker-timeOrigin.window.js` is in the tree and in the manifest but is
**not run**: `is_test_file()` takes a `.any.js` or a page, and a `.window.js` is
neither. `url/` keeps four of them and `dom/events` six under the same arrangement
— eleven files in the copy that no number counts — and it is worth
saying plainly that a file the runner does not discover measures nothing — the
copy is faithful to upstream, and the scoreboard is not widened by it.

## What the run said

19 subtests in 8 files, **11 green** at first run, and **8 failures that are the
engine's own**, each with a word in
[expected-failures.txt](../expected-failures.txt):

| word | rows | one line |
| :--- | ---: | :--- |
| `no-performance-timing` | 3 | `performance.timing` is not bound, so `toJSON()` has no `timing` to mirror and the frame test cannot say when either document began |
| `no-object-url` | 2 | `URL.createObjectURL` is not a function, so the blob worker never starts and its `timeOrigin` is never read |
| `no-cross-origin-isolation` | 2 | `self.crossOriginIsolated` is not a global at all |
| `no-idlharness` | 1 | the copy has no `/resources/idlharness.js`, so the file reports one `(harness)` failure |

No engine file moved. The suite reads **20,326 of 20,856 subtests in 521 files,
530 listed in 524 rows, 0 failing and unlisted**, which is `WPT_FLOOR`. Measured
on the merged tree twice over, because main moved under the branch twice while it
waited: Phase 1625 took `url/`'s 450-odd rows (523 listed in 517 rows at 20,314),
and Phase 1681 then fixed the composite-signal row this copy had listed for
`dom/abort` — leaving 516 rows and a suite at 20,315, with main's own roll-up and
floor still saying 523 and 20,314. `hr-time` adds 11 passes, 19 subtests, 8 files
and 8 rows on top of that.

## What is worth knowing from it

Seven subtests of seven about the clock itself pass, and they pass because Phase
1549 bound `Performance` as the interface it is rather than as a bag of methods —
one `EventTarget` per realm, one time origin per realm, `now()` rounded down to a
grid. A family vendored against a binding that was built properly costs nothing:
the 8 that fail are each about *another* interface (`PerformanceTiming`),
*another* feature (object URLs), *another* agent (cross-origin isolation) or
*another* tool (the IDL harness), and none of them about the arithmetic of
`now()`. That is the result a vendoring PR should be read for — the families that
come after this one will say the same thing about whichever subsystem they
touch, and a family that fails on its own subject would have meant the phase
before it was measured wrong.

Three things in it are decisions rather than bugs, and they are in
[finding 1715](../findings/1715-a-deprecated-interface-is-still-what-the-tests-ask.md):
whether to bind an interface the standard calls obsolete but every shipping
engine still answers, whether to take `idlharness.js` now that a second family
wants it, and whether the copy should keep files the runner cannot discover.
Task [1715](../tasks/1715-what-the-hr-time-family-reveals.md) keeps the three
gaps as work.
