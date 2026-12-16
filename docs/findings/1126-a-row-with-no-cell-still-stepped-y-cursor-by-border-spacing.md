# 1126. A table whose rows had no cells clamped `column_count` to `1` and added border spacing on both axes

`<table><tr></tr></table>` — a table with a row and no cell, and no sized
`<col>` or `<colgroup>` — measured `4px × 4px` (`offsetHeight` 4, first row at
`2, 2` of `0 × 0`, computed height `4px`) under the user-agent's `2px` border
spacing, and `10px × 10px` (`r0` at `5, 5`) under `border-spacing: 5px`, where
Chromium 158.0.0 gives `0 × 0` (`r0` at `0, 0`, computed height `0px`). With
`padding: 4px` (`content-box`) it measured `12px × 12px` (computed height `4px`)
instead of `8px × 8px` (`0px`), and with `height: 10px; box-sizing: border-box;
padding: 4px` it measured `12px` tall instead of `10px`.

## What it was

In `LayoutBox::layout_table` (`src/layout/FloatTableLayout.cpp`), an empty table
(`<table></table>`) or an empty row group (`<table><tbody></tbody></table>`) had
`grid.empty()` and took the early return without border spacing. A `<tr></tr>`
put an empty row in `grid`, entered the grid branch, and hit:

    if (column_count == 0) column_count = 1;

With `column_count` forced to `1`, `grid_width()` added `2 * spacing_x` and the
row-positioning loop started `y_cursor` at `caption_top + spacing_y` and added
`row_heights[r] + spacing_y` for every row, giving `(row_count + 1) * spacing_y`
vertically and `2 * spacing_x` horizontally even though the table had zero
columns. Meanwhile, empty row groups (`group.last_row == group.first_row`) in a
populated table were placed at `y = 0` instead of the preceding row's bottom,
and in a `grid.empty()` table were never positioned at all.

In Chromium 158, border spacing applies only when the table has at least one
column (`column_count >= 1`, from a cell in any row or from a `<col>` /
childless `<colgroup>` with a positive width or under `table-layout: fixed` with
a definite table width). When `column_count >= 1`, a cell-less `<tr></tr>` is a
real grid row and keeps `spacing_y` above and below it; when `column_count == 0`,
neither horizontal nor vertical border spacing is added.

## What closed it

Phase 1126
(`docs/phases/1126-a-table-row-with-no-cell-takes-no-border-spacing.md`)
materializes `<col>` and childless `<colgroup>` columns without clamping
`column_count == 0` to `1`, gates horizontal and vertical grid border spacing on
`column_count > 0`, preserves explicit table widths when `column_count == 0`,
and positions empty row groups at their flow position with zero height and zero
spacing.

`tests/suites/1126-a-table-row-with-no-cell-takes-no-border-spacing.cpp` locks
in the zero-column cases, padding/border/width/caption combinations, `<col>` and
`<colgroup>` column materialization (including HTML `width` attributes, fixed
surplus distribution, and `width: 0` bounds), collapsed outer borders with
cell-less `<col>` columns, and populated-table controls. Against Chromium 158,
#1113's 8,283-line `th` trial page mends 114 lines with 0 lost (`3871 -> 3757`),
and #1126's 4,867-line `er` trial page mends 703 lines with 0 lost
(`2768 -> 2065`).
