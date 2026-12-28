# Phase 739 — a span with no start takes the first free tracks

Task: section 3 of docs/tasks/704-the-reference-engine-laid-out-differently.md.
Phase 723 fixed the reported case (`grid-column: 1 / span 2`) and listed what it
left open. This takes the first two of those items. Finding 739.

- A `span N` with no start line was `auto` and took one track. `grid-column: span 2`
  on a three-column grid gave a 100px item at x=0, where Chromium gives it the first
  two tracks (200px), and it pushed the next item into the span.
- A `span N` on the end side was stored as an absolute end line, `start + N`, and
  only when the start was already set. A `grid-column-end: span 2` written before
  `grid-column-start` was lost.

Not taken here, and still open (see the list at the end): named lines, and the
implicit columns a line past the last track would create.

## What was wrong, and where it came from

Phase 723 (commit `d743e94b`) made the end side of a span into an absolute line,
`end = start > 0 ? start + n : 0`. That is correct when the start is already
known and wrong in both other cases: with no start the span is lost, and with
the start set afterwards the end line is already 0. The span was never kept as a
count of its own, so nothing could resolve it later. Phase 723 said in its own
"Still open" list that an auto start was not searched for; this is that search.

## What changed

- `StyleResolver.hpp`: four `*_span` counts, one per side (row start, row end,
  column start, column end). A side is either a line (its count is 0), `auto` (both
  0), or `span N` (line 0, count N). They are in the style hash and in the
  layout-relevant check.
- `StyleResolver.cpp`: `parse_grid_side` reads one side. The `grid-column` and
  `grid-row` shorthands and the four longhands store line and count, so the order
  of the longhands no longer matters. A shorthand with a side the grammar refuses, or
  with more than one `/`, is dropped whole and the item keeps what it had. The `grid-area` slash form now parses all four sides with `span` allowed, and
  a side left out is auto, as CSS says it is.
- `LayoutBox.cpp`: `grid_axis` turns one axis into a definite start and span, or an
  automatic one. With only an end line the span counts back from it, and cannot go
  before line 1. An automatic item covers its span's tracks, on rows and columns,
  and the placement loops look for a free run of that size. The loop shape is
  unchanged from Phase 723: row-locked items first, then column-locked and
  automatic items in one pass in source order, which is what CSS Grid §8.5 step 4
  says and what Chromium does (see the probe below).

## Measured

On the engine as it was (Phase 723, checked on this branch before the change):

| Case, 3 columns of 100px | Before | After |
|---|---|---|
| `grid-column: span 2`, first item | 100px at x=0 | 200px at x=0; the next item at x=200 |
| `grid-column-end: span 2; grid-column-start: 2` | 100px at x=100 | 200px at x=100 |
| `grid-column: span 2 / 4` | 100px at x=0 | 200px at x=100 |
| `grid-area: 1 / span 2 / 2 / 4` | (not parsed) | 200px at x=100 |

Chromium 158 on a scratch corpus of seven grids (not committed; it has the same
cases as the suite, one per grid, with ids), graded by `tools/reference/diff_reference.py`
with the page's own tolerance (0.75px): 22 of 23 boxes agree. The one that does not
is a plain grid with explicit rows that no item reaches, which is in the open list
below and does not involve a span. In the case of test 7 (a plain item, a column-locked
span, a plain item), Chromium puts the first item in row 1, the span in row 2 and
the last item in row 2, column 3; so does this engine.

The repository's reference corpus: `make reference-diff` — 28 pages measured, 129
boxes graded, 28 pages agree and 0 boxes disagree. The ledger did not change.

## Verification

- `make -j2 suite SUITE=grid_span_with_no_start_takes_the_first_free_tracks`: passes
  (seven groups of assertions; the suite is
  `tests/suites/739-a-span-with-no-start-takes-the-first-free-tracks.cpp`).
- Negative control: with the `origin/main` versions of the three source files
  restored, the suite fails at line 49, the first case (`grid-column: span 2`,
  expected 200px). The working files were restored byte for byte and rebuilt.
- `make suite SUITE=grid_span_takes_the_tracks_it_names` (Phase 723): still passes.
- `make -j2 test`: exit 0, 760 PASSED, 0 FAILED (after merging the current `main`).
- `make -j2 wpt`: 9570/9824 subtests, unchanged; `css-grid` runs (60 lines).
- `make -j2 render-conformance`: exit 0. Reftests 73/75 with the two recorded
  failures, 41/41 pages, canvas 45016/45016.
- `make asan` and `make deep` run in CI. After the push, the suite alone can be run
  under the sanitizer build with `make -j2 asan-suite SUITE=tests/suites/739-a-span-with-no-start-takes-the-first-free-tracks.cpp`,
  as AGENTS.md allows.

## Still open

- **Named lines.** `grid-column: a / b` with `[a]` and `[b]` line names is refused
  and the item is auto. Named areas through `grid-area` with four names already work;
  line names do not.
- **Implicit columns.** A column line past the last track is clamped into the last
  column. Rows grow to hold an item; columns do not. The spec creates implicit
  tracks here (§8.5). Not measured against Chromium.
- **Explicit rows no item reaches.** `grid-template-rows: 20px 20px` with one item
  in row 1 gives a 20px grid, and Chromium gives 40px. The row count comes from the
  placed items (`max_placed_row`), so an explicit row that is empty is dropped from
  the grid's height. This is not span code and was not traced to a commit.
- **`grid` shorthand.** There is no `grid` branch in `StyleResolver.cpp` that sets
  the line longhands, so a line value inside it is not applied. Not tested.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/layout/LayoutBox.cpp`, `tests/suites/739-a-span-with-no-start-takes-the-first-free-tracks.cpp`,
`docs/tasks/704-the-reference-engine-laid-out-differently.md`,
`docs/findings/739-a-span-with-no-start-was-auto.md`, `AGENTS.md` (row 4 only).
