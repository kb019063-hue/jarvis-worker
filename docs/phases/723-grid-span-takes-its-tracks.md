# Phase 723 — a grid item that spans tracks takes them

Task: section 3 of docs/tasks/704-the-reference-engine-laid-out-differently.md,
"A grid item that spans tracks is given the first track alone". The other three
sections (flex weights, grid-auto-rows, UA table spacing) are other pull
requests' work and are not changed here. Finding 723.

`grid-column: 1 / span 2` across `100px 1fr 2fr` with `gap: 8px` gave the item
100px here and 202.656px in Chromium, and the item after it landed in the
second column where Chromium puts it in the third. Page: `grid-tracks`
(`tests/reference/corpus/grid-tracks.html`), 2 boxes; and `grid-auto-flow` `#e`,
which spans two columns in the same way.

## What was wrong

Two things, and both had to change for the page to agree.

1. **The longhands and shorthands were never applied.** `grid-column`,
   `grid-row`, `grid-column-start/end` and `grid-row-start/end` had no cascade
   handler in `StyleResolver.cpp`. Only `grid-area` wrote the four line fields,
   so `grid-column: 1 / span 2` left the item at its auto column. The grammar
   (`GridGrammar.hpp`) canonicalised these values for the DOM and nothing else.
2. **Auto placement ignored occupied cells.** The auto cursor advanced through
   the tracks without checking what was already placed, so an item placed after
   a spanning one went back to column 1 and was drawn over it. Explicitly
   placed items did not mark their cells at all.

The span arithmetic in `LayoutBox.cpp` was already right: `grid-area: 1 / 1 / 2 / 3`
gave the item 202.667px.

## What changed

- `src/css/StyleResolver.cpp`: a branch for the six placement properties. A line is
  a positive integer or `auto`. `span N` on the end side is the start plus N, and
  a span with no start line to count from is left as `auto`, as before. A
  shorthand with one value is a start line, one track. Named lines are not
  handled here (they are `grid-area` names, as before).
- `src/layout/LayoutBox.cpp`, grid placement. Placement now follows the spec's
  order. Items with both lines named are placed first and mark their cells. Items
  fixed to a row take the first free column in that row. Items fixed to a column
  and the fully automatic items then go in source order on one cursor, and an
  item fixed to a column moves the cursor to its column and down to the first row
  where it is free. The occupancy map is a plain `vector<vector<bool>>`, grown
  on demand and clamped to the grid's columns.

## Measured

| Page | Before | After |
|---|---|---|
| `grid-tracks` (reference harness) | 2 of 6 boxes disagree, worst 102.656px | 0 of 6 |
| `grid-auto-flow` | 1 of 6, worst 102px | 0 of 6 |
| `#c4` width / x (Chromium 202.656 / 0) | 100 / 0 | 202.667 / 0 |
| `#c5` x (Chromium 210.656) | 108 | 210.667 |

`tests/reference/ledger.json`, written by `tools/reference/diff_reference.py
--write`: the two pages are now at 0 and their lines are removed. The flex pages
keep their recorded counts (`flex-grow-shrink` 4 of 6, `flex-grow-weighted` 4 of
6), which are section 1's work.

`make reference-diff`: 26 pages agree with Chromium, and 8 boxes disagree, all
on the two flex pages (4 each, recorded and unchanged). Before the change it was
24 pages and 11 boxes: the two grid pages' 3 boxes are the difference.

## Verification

- `make -j2 build/test_suite`, then the suite `grid_span_takes_the_tracks_it_names`
  (`tests/suites/723-grid-span-takes-its-tracks.cpp`): passes. Before the change
  it fails on its first assertion, the reference page's span width.
- `make -j2 test`: exit 0, 744 of 744 engine suites.
- `make -j2 wpt`: exit 0. 9570/9824 subtests, as before. Every failure is listed,
  and no css-grid file gained a failure (`0 fail and are not listed`).
- `make -j2 render-conformance`: exit 0. Canvas 45016/45016.
- `make reference-diff`: exit 0.
- `make -j2 asan-suite SUITE=tests/suites/723-grid-span-takes-its-tracks.cpp`:
  run after the push (see the pull request).

## Still open

- A span with an auto start (`grid-column: span 2` alone) is still `auto` here.
  Chromium places it in the first free run of two tracks. The fix is in the
  placement loop, which does not yet search for a span run; this change does
  not add it.
- `span` in the end longhand depends on the start longhand already being set.
  A later `grid-column-start` does not recompute an earlier `grid-column-end: span N`.
- `grid-row: 1 / span 2` gives the item its two rows (its height is the two
  rows and the gap), but the row placement follows the rules above, and it has
  not been compared against a page of its own.
- Named lines (`grid-column: a / b` with `[a]` line names) are still not
  resolved by the longhands.

## Files

`src/css/StyleResolver.cpp`, `src/layout/LayoutBox.cpp`,
`tests/suites/723-grid-span-takes-its-tracks.cpp`, `tests/reference/ledger.json`,
`docs/tasks/704-the-reference-engine-laid-out-differently.md`,
`docs/findings/723-a-spanning-item-was-given-its-first-track.md`
