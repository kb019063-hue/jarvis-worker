# Phase 1343 — The year a date may name ends at a million, not four hundred thousand

Finding 1343. Phase 594 put a guard in `make_time`: a balanced year past
+-400,000 answers `NaN`, before any conversion. Phases 594 and 1332 both
left the same remainder on the row — that guard is not the exact
finite-time-value boundary `MakeDay` names. This phase measures the guard
against the reference engine and against integer arithmetic, and replaces
it with the boundary that measurement found. **The guard was wrong:**
balanced years to a million and beyond are reachable as finite dates when
the day or time components cancel the year back inside the +-8.64e15 range,
and the reference engine answers them.

## What was wrong

The guard looked only at the balanced year. It could not see the other
components, so it refused dates whose final time value is well inside the
finite range: `Date.UTC(500000, 0, 1, -4365641328)` — the first of January
in the year 500000, with an hour count that cancels it back to the epoch —
answered `NaN` here and `0` in the reference engine. The same was true for
cancelling day, minute, second and millisecond components, at balanced
years 400001, 500000 and 1000000, on both signs.

## The measurement

Probed against Node (V8, the engine Chromium ships) before the change:

- Cancelling dates at balanced years 400001, 500000 and 1000000 answer
  exactly in the reference engine, by the hour door and by the day door:
  the epoch, the range maximum 8640000000000000 and the range minimum
  -8640000000000000, all exact. One hour past the maximum is `NaN` there,
  as here.
- The reference engine bounds the raw arguments, exactly: year 1000000 is
  accepted and 1000001 is `NaN`, on both signs; month 10000000 is accepted
  and 10000001 is `NaN`, on both signs. Composed with month normalization
  those bounds give the balanced window [-1833334, 1833333] — reached at
  the edges by `(1000000, 10000000)` and `(-1000000, -10000000)`, and
  proved case by case in the oracle.
- For very negative balanced years the reference engine's day count is a
  day late (the year -500000 cancelling to the epoch answers 86400000
  there, 0 by integer arithmetic; in-range negative years agree). The
  engine follows the integer arithmetic, as Phase 594 settled for the
  cancelling months: on `main` those readings were `NaN`, which already
  differed from the reference, so nothing the reference had right is lost.
- The setter door is not the constructor door here, in either engine:
  `setUTCFullYear` with a cancelling hour answers `NaN` in the reference
  engine and here alike, so the oracle's second door is the constructor
  now, with the timezone pinned. The pre-existing readings are unchanged
  by the door swap: **196/196** on a binary built from `main` at `d3b968a`.

## What changed

- `src/js/BuiltinsDate.cpp`: the balanced-year guard is now two zones. Up
  to 400000 nothing moved — the Phase 594/1332 cancelling months, whose
  balanced year is small however huge the raw year and month are, keep
  their answers. Past 400000 the measured reference window applies: raw
  year within +-1000000, raw month within +-10000000, balanced year within
  [-1833334, 1833333]. Inside the window every intermediate day count is
  an exact integer in binary64 (the era count is at most 4584), and the
  assembly order matches the reference engine's. Outside it the answer
  stays `NaN`, as on `main`.
- `tools/conformance/verify_date_month_overflow.py`: generalised from
  month-only cases to full argument lists, and given Phase 1343's 68 year
  cases — raw-bound cancellations, hour/day/minute/second/millisecond
  cancellations to the epoch and both range bounds, month-door entries to
  and out of the window, and the range controls. Expected values are
  exact integer arithmetic, then the window, then the clip. Node is a
  control only where it agrees with the integer answer (**126/126**
  portable readings); the negative balanced years where its day count is
  a day late are engine-only, like the cancelling months before them.
- `tests/suites/1343-the-year-a-date-may-name-ends-at-a-million.cpp`:
  those 68 cases, each asked through `Date.UTC` and the constructor under
  a pinned UTC zone: **136 readings**. The suite pins `TZ` itself, as
  suite 615 does, so the local constructor door is the UTC door on any
  host.

## Verification

- `python3 tools/conformance/verify_date_month_overflow.py --binary build/litebird`:
  **332/332** date checks agree with integer arithmetic and the year
  window; Node agrees with **126/126** portable controls. Against a
  binary built from `main` at `d3b968a` the same command reads **244/332**
  — the 88 readings this phase changes, all of them `NaN` there and the
  exact finite answer here; the 196 pre-existing readings pass on both.
- `make -j2 suite SUITE=tests/suites/1343-the-year-a-date-may-name-ends-at-a-million.cpp`:
  the suite passes alone (136 readings over 68 cases), and alone in the
  sanitizer build by `make asan-suite SUITE=tests/suites/1343-the-year-a-date-may-name-ends-at-a-million.cpp`
  (run serially here: two sanitizer compiles side by side OOM-kill this
  sandbox, as Phase 1332 found).
- `make -j1 fuzz`: every part clean (parser, media 2,400 cases, colour, brotli,
  network 57 curated + 150 mutations, 0 findings).
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=<main binary> --binary after=build/litebird built-ins/Date`:
  **602/610** on both, 0 gained and 0 lost.
- `make -j2 test`: **1184/1184** engine suites and **114/114** cross-origin
  checks passed.
- `make -j2 conformance`: **1973/1973**. `make -j2 js-conformance`:
  **1201/1203**, everyday probes **90/90**. `make -j2 dom-conformance`:
  **678/678**, everyday **68/68**. `make -j2 url-conformance`: **1188/1188**.
  `make -j2 xml-conformance`: **1718/1718**. `make -j2 wpt`:
  **10123/10384**, 261 listed, **0 unlisted**. `make -j2 diff-trees`: 6,000
  random pages and fragments, 0 differ. `make -j2 diff-xml`: 4,000
  documents, **0 differ**; round trip **3000/3000**.

## Still open

- Setter doors with cancelling time components (`setUTCFullYear` with a
  huge cancelling hour): `NaN` in the reference engine and here alike, so
  unchanged and unmeasured beyond that agreement.
- Balanced years past the window reached with a raw year or month past
  the reference bounds: `NaN` here, as the reference answers; exact
  integer arithmetic would accept some of them by cancellation (the
  Phase 594 zone excepted, whose balanced years are small). The window is
  the reference boundary measured, not a spec theorem.
- The reference engine's day count for very negative balanced years is a
  day late; the engine answers the exact integer value. Recorded above.
