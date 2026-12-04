# Phase 758 — an explicit grid row that no item reaches is part of the height

Task: section 3 of docs/tasks/704-the-reference-engine-laid-out-differently.md,
the item Phase 739 listed as "Explicit rows no item reaches". Finding 758.

`grid-template-rows: 20px 20px` with one item in row 1 made a 20px grid, where
Chromium makes it 40px. An empty grid with two explicit rows was 0px, where
Chromium makes it 40px. The grid's height and the gaps between its tracks were
taken from the placed items, so a declared row that no item reached was dropped.

## What was wrong

`LayoutBox::layout_grid` set the number of rows to the rows the items were
placed in, `max_placed_row`, and sized only those. The explicit template was
read for each row it named that an item had reached, and never for a row past
that. An empty explicit row therefore had no size and no gap. An empty grid
returned early with its `height`, or 0, and never read the template.

The origin is the first grid layout, commit `cb01285b`. It sized the rows as
`(items + columns - 1) / columns`, which counts the items and not the template,
and its empty-grid return took `style.height`. Phase 14 (`9b2e609f`) changed the
count to the rows the items were placed in, `num_rows = max(1, max_placed_row)`,
and kept the defect. Phase 723 (`d743e94b`) rewrote the placement and left the
count alone. Found with `git log -S` on the exact lines, after
`git fetch --unshallow`.

## What changed

- `src/layout/LayoutBox.cpp`, the row count of a grid:
  `num_rows = max(1, max_placed_row, grid_template_rows.size())`. The explicit
  template is counted whole, so a row no item reaches is a row, and it takes its
  declared length, and the gaps are laid out between it and its neighbours.
- `src/layout/LayoutBox.cpp`, the empty-grid branch: when no height is set and
  the grid has explicit rows, its height is the sum of the fixed rows (negative
  entries, which are `auto` or `fr`, count as 0) plus the row gap between them.

Nothing else moves. An item's own row is unchanged, and a grid whose items reach
every explicit row is unchanged (suite case 6: two columns, three items, two
explicit rows and one implicit row).

## Measured

Chromium 158 on the same page, graded by `tools/reference/diff_reference.py`:

| Grid | Before | After | Chromium |
|---|---|---|---|
| `#g1`, rows `20px 20px`, one item | 20px | 40px | 40px |
| `#g2`, rows `20px 20px 30px`, gap 4px, one item | 20px | 78px | 78px |
| `#g4`, empty, rows `20px 20px` | 0px | 40px | 40px |
| `#g5`, rows `10px 10px 10px`, two items | 10px | 30px | 30px |
| `#g6`, rows `20px 20px 20px`, row gap 6px, `grid-row: 1 / span 2` | 46px | 72px | 72px |

The "Before" values are `main`'s `LayoutBox.cpp` built and dumped on the same
page. On that code 13 of the 14 boxes disagree with Chromium, worst 138px (the
grids above shift the ones below them). After the fix, 0 of 14 disagree.

The page is now in the reference corpus as `tests/reference/corpus/grid-explicit-rows.html`
(14 boxes, 0 disagreeing). `tests/reference/ledger.json` gains that one line;
the other lines are unchanged. `make reference-diff`: 29 pages, 143 boxes,
29 pages agree, 0 boxes disagree.

The `grid-row: 1 / span 2` case in `#g6` is the first comparison against Chromium
of a `grid-row` span on a page of its own, which Phase 723 listed as not done.
It agrees, on this one page.

## Verification

- `make -j2 suite SUITE=explicit_grid_row_is_part_of_the_height`: passes.
  With `main`'s `LayoutBox.cpp` restored it fails at line 38, the first case.
- `make -j2 test`: exit 0, 769 PASSED, 0 FAILED.
- `make -j2 wpt`: 9570/9824 subtests, as before.
- `make -j2 render-conformance`: exit 0. Reftests 74/76, with two recorded
  failures (AVIF decoding and the bidi reordering of inline atomic boxes, neither
  a grid case). 41/41 pixel pages. Canvas 45016/45016.
- `make reference-diff`: 0 boxes disagree on all 29 pages.
- `make -j2 suite SUITE=grid_span_takes_the_tracks_it_names` (Phase 723's suite): passes.

`make asan` and `make deep` run in CI and were not run in the sandbox.

## Still open

- **Named lines.** `grid-column: a / b` with `[a]` and `[b]` line names is refused
  and the item is auto (Phase 739 lists it).
- **Implicit columns.** A column line past the last track is clamped into the last
  column. Columns do not grow; rows do. Not measured against Chromium (Phase 739).
- **`grid` shorthand.** Line values inside it are not applied (Phase 739).
- **Empty grids with `auto` or `fr` tracks.** The empty-grid height counts them as
  0. This is not compared against Chromium; the suite and the corpus page have
  only fixed explicit rows.

## Files

`src/layout/LayoutBox.cpp`, `tests/suites/758-an-explicit-grid-row-is-part-of-the-height.cpp`,
`tests/reference/corpus/grid-explicit-rows.html`, `tests/reference/ledger.json`,
`docs/tasks/704-the-reference-engine-laid-out-differently.md`,
`docs/findings/758-explicit-grid-rows-were-dropped.md`, and the row of
`AGENTS.md`'s table for task 704.
