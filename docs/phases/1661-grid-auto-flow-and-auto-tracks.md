# `grid-auto-flow` places columns, and an `auto` track sizes to its content

**Phase 1661** makes two grid behaviours match Chromium 158: `grid-auto-flow` now steers the
auto-placement (`column` fills a column of the explicit rows top to bottom before the next, with
implicit columns made as needed; `dense` back-fills earlier holes), and an `auto` track sizes to
its content instead of standing for a `1fr`, so `justify-content` distributes the room an `auto`
track leaves. Finding 1661 says what was measured. The row is ROADMAP row 13 (flexbox and grid
layout), and its task is `docs/tasks/1661-grid-auto-flow-and-auto-tracks.md`.

What changed, in three files:

- `include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`: `ComputedStyle::grid_auto_flow`
  (bit `column`, bit `dense`), parsed from `grid-auto-flow` and hashed with the rest of the grid
  properties. `auto` in a track list (and as the maximum of a `minmax()`) is the -1 maximum an
  implicit auto track has, and the flat legacy list keeps its `-1` for it.
- `src/layout/LayoutBox.cpp`, `layout_grid`: the auto-placement pass runs column-major when the flow
  is `column`, in bands of the explicit rows (one band when there are none), and starts from the
  first cell for every item when it is `dense`. Explicit auto tracks now take their items'
  contributions, as implicit ones did.

## Verification

- Chromium 158.0.0 and the engine agree on the 31 rectangles of the phase's probe
  (`.scratch-next/fg/suite.html`, not committed): column flow with fixed and with auto columns,
  implicit columns after explicit rows, `dense` back-filling a hole in row and column flow, and an
  auto track under `center`, `space-between` and `end`.
- Further probes of the same kind agreed: a battery of 46 flex and grid boxes (every case except the
  fractional widths below); `minmax(40px, auto)`, `repeat(2, auto)` and an `auto` track with a
  `1fr` beside it (`.scratch-next/fg/page4.html`).
- The suite `tests/suites/1661-grid-auto-flow-and-auto-tracks.cpp` holds the 31 rectangles to
  Chromium's answers.
- `make reference-diff`: 36 pages agree with Chromium, 321 boxes graded, 0 disagree.
- `make render-conformance`: 95/95 and 41/41 pages match their reference pixels.
- `make reftests`: 502 pairs from 808 pages; 373 agree and 129 disagree. The ledger (129 pairs)
  is exactly the disagreeing set, so no pair moved.
- `tools/ci/check_docs.py`, `tools/ci/check_suites.py`, `make check-numbers`: 0 failures.
- `make test`: the grid suites pass. The sandbox's run aborts in a WebSocket test that waits on a
  local socket with a fixed deadline; that test failed in a different place on each of four runs
  here, and it is recorded as a sandbox fault (CI's build and test job is the record).

## Still open

- `justify-content: start` and `normal` share one value in the engine, so `start` stretches auto
  tracks as `normal` does; Chromium keeps `start` tracks at their content width. Splitting the two
  needs a value of its own in `JustifyContent`.
- An empty item with no width in an auto track under `justify-items: center` is stretched to the
  track; Chromium centres it at its content width of zero.
- Fractional track widths: Chromium rounds track sizes to 1/64 px (`93.328125`); the engine keeps
  the exact quotient (`93.333…`).
