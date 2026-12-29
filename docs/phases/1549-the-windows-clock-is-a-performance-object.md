# Phase 1549 — the window's clock is a `Performance`, and an event reads it

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run family by
family". [Phase 1440](1440-the-dom-events-family-is-vendored-run-and-measured.md) vendored
`dom/events` and listed what failed under fourteen words; Phase 1515 took the fully-active
rule and Phase 1525 the body-element handler attribute, leaving thirteen. This phase takes two
of the rest at once, because they are one clock: **`no-performance-interface` (7 rows) and
`unclamped-event-timestamp` (1 row), eight rows, and now none of them.**

## What was wrong

Two things, and the tests cannot tell them apart, which is why one word covered both.

**There was no `Performance` interface.** There was a `performance` — a plain object the
interpreter built, with a `now` of its own and a `timeOrigin` set to `Date.now()` at that
moment. So:

- `performance instanceof EventTarget` was false and `performance.addEventListener` was not a
  function, which is what `event-global-event-targets.html` and
  `passive-by-default-non-node.html` ask about a `Performance` in their lists of event targets
  (the other entries — `EventTarget`, `AbortSignal`, `FileReader` — passed, because those are
  interfaces);
- `Object.prototype.toString.call(performance)` said `[object Object]`;
- `typeof Performance` said `undefined`, and `new Performance()` could not be refused, because
  there was nothing to refuse with.

**There were two clocks.** `Event.timeStamp` was measured from `EventsPart::origin`, and that
part is created when the page's *first event* is made; `performance.now()` was measured from a
`time_origin` the interpreter took when the script started. A page that waited before it
dispatched anything therefore had an event timestamp *behind* its own `performance.now()` by
however long it waited — four subtests of `Event-timestamp-high-resolution.html`, which put
samples of one on either side of the construction of the other, and the fifth of
`Event-timestamp-high-resolution.https.html` beside them.

And the timestamps were not coarsened at all: `Event-timestamp-safe-resolution.html` takes the
greatest common divisor of a thousand differences between constructed events, and the raw
clock gave 3 µs, 4 µs and 7 µs, whose divisor is 1.

## What changed

- **`src/js/DomWindowBindings.cpp`** registers `Performance` as an interface —
  `{"Performance", "EventTarget", setup_performance, nullptr, 0, nullptr}`, so it is an
  `EventTarget`, is not constructible by script, and answers `instanceof` and the brand check
  like every other one. `setup_performance` gives it `now()`, `timeOrigin` and `toJSON()`;
  `now()` reads `dom::time_now`, the same function an event's `timeStamp` comes from, which is
  what makes the two comparable at all. `timeOrigin` is worked out once and kept in the object,
  because an origin that moves each read is not an origin. The window's `performance` attribute
  returns the realm's one object (`performance_object`, exported for the case below).
- **`src/js/DomEventBindings.cpp`** rounds `time_now` down to a multiple of 5 microseconds, so
  every timestamp that comes out of it — an event's, and `performance.now()`'s — falls on the
  grid, and the clock stays monotonic because the rounding only ever goes down. The same file
  gains the `GamepadEvent` row of the event family (the interface the https copy of the
  timestamp test constructs); the devices themselves are another row of the table.
- **`src/js/JsInterpreter.cpp`** no longer builds a `performance` for a page — a page reads it
  off its window, as it reads `screen` and `navigator` — and takes the realm's clock once at
  startup, which is what fixes the time origin to the start of the page instead of to its
  first event. A realm with no window of its own (a worker's, a host script's) is given the
  same interface there, since it has the same clock.
- **`include/litebird/js/DomBindings.hpp`** declares `performance_object` and nothing else.

## Measured

`make wpt` on this head: **19,693 of 20,800** subtests pass in 507 files, **1,107** fail as
listed and 0 fail unlisted; `WPT_FLOOR` moves 19,685 → 19,693 with the merge of the
lot that carried #1513.

The phase was first measured at `main fe1c678`, before that lot landed, and every figure here is
the one taken after `6178b96` was merged in: #1513 took 73 rows of `no-body-form-data` off the
list (19,612 → 19,685) and #1530 changed `src/js/DomEventBindings.cpp` and
`src/js/DomWindowBindings.cpp` beside this phase's own edits, merging with them cleanly. The
family's own figures did not move across that merge — `dom/events` reads 615 of 869 either side
of it — and **1,350 unit suites passed on the merged head, 0 failures**.

The eight rows that leave
`tests/wpt/expected-failures.txt` are all of both words —

| file | rows |
| --- | --- |
| `dom/events/Event-timestamp-high-resolution.html` | 4 (`MouseEvent`, `KeyboardEvent`, `WheelEvent`, `FocusEvent`) |
| `dom/events/Event-timestamp-high-resolution.https.html` | 1 (`GamepadEvent`) |
| `dom/events/Event-timestamp-safe-resolution.html` | 1 |
| `dom/events/event-global-event-targets.html` | 1 (`window.event is set when dispatching on Performance`) |
| `dom/events/passive-by-default-non-node.html` | 1 (`wheel listeners on Performance are not passive by default`) |

— and no other line moved, which is the shape a listing should have when a phase takes a rule:
the count rises by eight and the list falls by eight.

`dom/events` on its own — `python3 tools/conformance/run_wpt.py --filter dom/events` — reads
**615 of 869** subtests in 179 tests, **254** failing as listed in 248 lines under eleven words,
0 unlisted (the family reports 869 at the copy re-pinned in December where Phase 1440 measured 860).

The rest of the tree is where `main` left it, which for a change to the clock is the thing to
check: **1,333 unit suites, 0 failures**; tree-construction conformance 1,973/1,973; DOM
678/678; JS 1,202/1,203; URL 1,188/1,188; XML 1,718/1,718; `run_wpt.py --self-test` 39/39;
`check_docs.py --base origin/main` and `check_numbers.py` 0 failures. The suites that busy-wait
on `performance.now()` — 1049 and 1476, which spin until a millisecond target passes — are the
ones a coarsened clock could have stalled, and both hold: their waits are 4 ms to 30 ms against
a 5 µs grid.

`tests/suites/1549-the-windows-clock-is-a-performance-object.cpp` holds the engine to it in
twenty-one sentences — and it fails without the phase: put the four engine and header files back
to `main` and the suite stops at its first sentence, `performance instanceof EventTarget`,
which is the plain object's answer. The twenty-one hold: the brand and the `instanceof`s, `new Performance()` refused, one object
per window, a `timeStamp` between two `performance.now()` samples for each of the five
constructed types, `timeOrigin` stable across reads and agreeing with `Date.now()`,
`JSON.stringify(performance)`, the grid itself (no sample off it, and the clock demonstrably
moving), a dispatch at `performance` that runs the listener and sets and clears `window.event`,
a non-passive `wheel` listener, the `GamepadEvent` members, and an iframe's clock being its own
object on the same instant.

The sanitizer lane is CI's, as ever: `make asan-wpt`'s `WPT_ASAN_FLOOR ?= 12000` is stale by
about 7,000 subtests since `url/` landed and this phase moves it further — said on the board
(#1378) rather than guessed at here, and `WPT_ASAN_ABSENT ?= 120` is untouched by eight rows.

## What is left of the family

Eleven words remain, listed in `tests/wpt/README.md`: the three big subsystem absences
(`no-scroll-animation` 78, `no-user-input-channel` 61, `no-animation-timeline` 49),
`form-activation-on-dispatched-click` 28, `not-fully-active-listeners` 12 (the rule #1515
carries), and then six small ones — `window-event-semantics` 6, `cross-realm-handle-event` 5,
`incumbent-global-across-frames` 4, `error-event-across-globals` 2,
`shadow-retarget-related-target` 2, `is-trusted-not-an-own-accessor` 1. Of the clocks, three rows of the table stay open:

- **User timing is not bound.** `mark()`, `measure()`, `clearMarks()`,
  `clearMeasures()` and the entries live on the same interface and were not needed by any test
  in the family; `performance.toJSON()` says only what the object knows.
- **The wider grid is not taken.** A cross-origin-isolated agent cluster is coarsened to
  100 microseconds instead of 5; this engine has no `crossOriginIsolated`, so no cluster of it
  is isolated, and there is nothing to measure until that lands.
- **`requestAnimationFrame`'s timestamp is the frame clock's own arithmetic.** It now starts at
  the same moment the realm's clock does, because the startup read pins both, so the two agree
  to the microsecond — but the callback should be handed *this* clock's number, and one frame's
  callbacks should all get it, which is findings 1030 and 1049's rule with a time origin on
  top. The suites that count frames are the ones to watch if that is retaken.
