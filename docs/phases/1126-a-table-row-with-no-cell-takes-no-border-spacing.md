# Phase 1126 — a table row with no cell takes no border spacing when the table has no columns

Task: "A table row with no cell takes the border spacing above and below it" (`docs/tasks/1124-a-table-row-with-no-cell-takes-the-border-spacing.md`).
Finding 1126; agent Solis.

## 1. What was wrong

In `LayoutBox::layout_table` (`src/layout/FloatTableLayout.cpp`), an empty table
(`<table></table>`) or a table with only empty row groups
(`<table><tbody></tbody></table>`) had `grid.empty()` and returned early without
adding any `border-spacing`. A cell-less row (`<table><tr></tr></table>`),
however, pushed one empty row onto `grid`, entered the grid branch with
`row_count == 1`, and then clamped `column_count` from `0` to `1`:

    if (column_count == 0) column_count = 1;

Because `column_count` was forced to `1`:

1. `grid_width()` added `2 * spacing_x` (`4px` under the user-agent's `2px`
   spacing, `10px` under `border-spacing: 5px`), even though the table had no
   cells and no sized columns.
2. `y_cursor` started at `caption_top + spacing_y` and stepped by
   `row_heights[r] + spacing_y` for every row, giving `(row_count + 1) * spacing_y`
   (`4px` by default, `10px` under `border-spacing: 5px`, `20px` for three empty
   `<tr>`s, `25px` across four empty `<tr>`s in `<thead>`/`<tbody>`/`<tfoot>`).
3. Row and row-group boxes were offset by `spacing_x` horizontally and `spacing_y`
   vertically (`@2,2` by default, `@5,5` under `border-spacing: 5px`), and under
   `width: 200px; border-spacing: 5px` narrowed to `190px` instead of `200px`.
4. Empty row groups (`group.last_row == group.first_row`) were left at `y = 0`
   (or `(0, 0, 0, 0)` when `grid.empty()`) instead of sitting at the top of the
   rows region or the bottom of the preceding row.

Against Chromium 158.0.0 (`build/reference`) with
`body { margin: 0; font: 16px/20px monospace }` in a `300px` parent:

| table | Chromium 158 | before | after |
| :--- | :--- | :--- | :--- |
| `<table><tr></tr></table>` (UA `2px` spacing) | `0 × 0`, `r0 @0,0` | `4 × 4`, `r0 @2,2` | `0 × 0`, `r0 @0,0` |
| `border-spacing: 5px`, `<tr></tr>` | `0 × 0`, `r0 @0,0` | `10 × 10`, `r0 @5,5` | `0 × 0`, `r0 @0,0` |
| `border-spacing: 5px`, `<tr></tr><tr></tr><tr></tr>` | `0 × 0`, `tbody @0,0 0×0` | `10 × 20`, `tbody @5,5 0×10` | `0 × 0`, `tbody @0,0 0×0` |
| `box-sizing: content-box; padding: 4px`, `<tr></tr>` | `8 × 8` (`cs.height: 0px`), `r0 @4,4` | `12 × 12` (`4px`), `r0 @6,6` | `8 × 8` (`0px`), `r0 @4,4` |
| `box-sizing: border-box; padding: 4px`, `<tr></tr>` | `8 × 8` (`cs.height: 8px`), `r0 @4,4` | `12 × 12` (`12px`), `r0 @6,6` | `8 × 8` (`8px`), `r0 @4,4` |
| `height: 10px; box-sizing: border-box; padding: 4px`, `<tr></tr>` | `8 × 10`, `r0 @4,4` | `12 × 12`, `r0 @6,6` | `8 × 10`, `r0 @4,4` |
| `width: 200px; border-spacing: 5px`, `<tr></tr>` (auto or `fixed`) | `200 × 0`, `r0 @0,0 200×0` | `200 × 10`, `r0 @5,5 190×0` | `200 × 0`, `r0 @0,0 200×0` |
| `<col><tr></tr>` (`width: auto` or `0`), `border-spacing: 5px` | `0 × 0`, `r0 @0,0` | `10 × 10`, `r0 @5,5` | `0 × 0`, `r0 @0,0` |
| `<col style="width: 80px"><tr></tr>`, `border-spacing: 5px` | `90 × 10`, `r0 @5,5 80×0` | `90 × 10`, `r0 @5,5 80×0` | `90 × 10`, `r0 @5,5 80×0` |
| `<colgroup span="2" style="width: 40px"></colgroup><tr></tr>`, `5px` | `95 × 10`, `r0 @5,5 85×0` | `10 × 10`, `r0 @5,5 0×0` | `95 × 10`, `r0 @5,5 85×0` |
| `<tr></tr><tr><td>20×20</td></tr>`, `border-spacing: 5px` (control) | `30 × 35`, `r0 @5,5`, `r1 @5,10` | `30 × 35`, `r0 @5,5`, `r1 @5,10` | `30 × 35`, `r0 @5,5`, `r1 @5,10` |
| `<thead>20×20</thead><tbody></tbody><tfoot>20×20</tfoot>`, `5px` | `30 × 55`, `tbody @5,25 20×0` | `30 × 55`, `tbody @5,0 20×0` | `30 × 55`, `tbody @5,25 20×0` |

Crucially, Chromium 158 distinguishes a table with **zero columns**
(`column_count == 0`) from a cell-less `<tr></tr>` inside a table that **does**
have at least one column (`column_count >= 1`, from a cell in another row or a
sized `<col>`/`<colgroup>`): when `column_count >= 1`, a cell-less `<tr></tr>`
is a real grid row and keeps `spacing_y` above and below it (`35px` in the
control row above, `60px` between two `20px` rows), whereas an empty row group
(`<tbody></tbody>` with no `<tr>`) adds no row and takes no spacing.

## 2. What changed

All edits are in `LayoutBox::layout_table` (`src/layout/FloatTableLayout.cpp`):

- **Column materialization without clamping `0` to `1`.** Childless
  `<colgroup>` elements are recorded in `cols` alongside `<col>` elements so a
  specified width on `<colgroup span="N">` reaches its columns. After placing
  cells, `column_count` is extended by `<col>` / childless `<colgroup>` entries
  when `table-layout: fixed` has a definite table width or when the column box
  specifies a positive CSS length/percentage width or HTML `width` attribute
  (`cs.width > 0.0f || cs.width_percent > 0.0f ||
  has_positive_width_attribute(col_entry.box)`), and stays `0` when neither
  cells nor sized columns exist. In `table-layout: fixed` with an explicit table
  width and all columns specified, surplus width scales columns up to fill the
  available grid width; in automatic layout with an explicit table width,
  `<col>`/`<colgroup>` preferred widths grow columns only up to the table's
  target width (`width: 0` is not widened by a column's preferred width when no
  cell stands in it).
- **Zero grid border-spacing when `column_count == 0`, and collapsed outer
  borders across occupied columns.** `grid_spacing_x` and
  `grid_spacing_y` are `spacing_x` and `spacing_y` when `column_count > 0` and
  `0.0f` when `column_count == 0`. `grid_width()` returns `0.0f` when
  `column_count == 0`, an explicit table `width` still sets `total` when
  `column_count == 0` (in both automatic and fixed table layout), `y_cursor`
  steps by `grid_spacing_y`, and `row_grid_x` / `row_grid_width` omit outer
  spacing when `column_count == 0`. In `resolve_collapsed_borders`, top and
  bottom perimeter coverage checks `cell_column_count` so a trailing cell-less
  `<col>` column does not prevent outer top/bottom border collapse on the
  occupied columns.
- **Row-less row groups (`<thead></thead>`, `<tbody></tbody>`, `<tfoot></tfoot>`).**
  In `grid.empty()` tables, `empty_w` is `0` when `width: auto` and there are no
  captions (and respects `box-sizing` when `s.width >= 0`), so both the table's
  content box and empty row groups take `empty_w` (`0` when unsized, `100` under
  `width: 100px`) below top captions with height `0`. In tables that do have
  rows, an empty row group (`group.last_row == group.first_row`) sits at
  `caption_top` before row `0` or at `row_top[first_row - 1] +
  row_heights[first_row - 1]` after the preceding row, with height `0`.

## 3. How it was verified

- **Chromium 158 differential trials (`tools/watch/try.sh` against `origin/main`):**
  - On the `th` trial page from #1113 (8,283 lines across 1,616 tables):
    `th: 8283 lines; differ from the browser: main 3871, with it 3757; mended 114, LOST 0`.
    All 114 mended lines are in `"a row with no cell"` (including all 20 lines
    that #1113 exposed on `height: 0` and `height: 10px` with `border-box;
    padding: 4px`).
  - On Lander's `er` trial page (#1126, 4,867 lines across 15 table styles × 45
    HTML contents + 6 CSS-table contents + 8 HTML attribute sets + dynamic
    `insertCell`/`deleteCell`/`insertRow`):
    `er: 4867 lines; differ from the browser: main 2768, with it 2065; mended 703, LOST 0`.
  - On a focused 37-table border-spacing and empty-row/group trial:
    `spacing1126: 110 lines; differ from the browser: main 73, with it 1; mended 72, LOST 0`
    (the single remaining line is the `20px` outer line-box strut after an
    empty `display: inline-table`, whose own box is `0 × 0` in both).
- **Unit, sanitizer, reftest, and conformance gates:**
  - `make -j2 suite SUITE=tests/suites/1126-a-table-row-with-no-cell-takes-no-border-spacing.cpp`
    passes (`a_table_row_with_no_cell_takes_no_border_spacing`), and
    `python3 tools/ci/check_suites.py` passes.
  - `make -j2 asan-suite SUITE=tests/suites/1126-a-table-row-with-no-cell-takes-no-border-spacing.cpp`
    passes cleanly under `-fsanitize=address,undefined`.
  - Full `./build/test_suite` passes all 1,022 suites; `make reftests` matches
    the pinned ledger (`363 agree, 139 disagree`); `make conformance` passes
    `1973/1973 (100.0%)`; `make wpt` passes `9570/9824` (`0` unlisted failures).

## 4. What is still open

Nothing in border-spacing of cell-less rows or row-less row groups. On the `th`
page, the remaining 243 lines under `"a row with no cell"` belong to four
orthogonal table features shared with the other content shapes on that page:
`min-height`, `max-height`, and percentage `height` on tables (121 lines);
distributing surplus explicit table `height` onto row and row-group boxes (64
lines); `border-collapse: collapse` on zero-column tables, where Chromium
collapses the table border to `0` (`offsetHeight` `0` instead of `6`, 38 lines);
and HTML `<table>`'s user-agent `box-sizing: border-box` and `clientHeight` with
a separate `border: 3px solid` (20 lines).
