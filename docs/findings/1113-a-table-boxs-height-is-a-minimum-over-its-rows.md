# 1113. A table box's `height` was not laid out

A table box's specified `height` was neither a floor over its rows nor kept
when the table was empty: an empty `display: table` with `height: 10px` was
`0px` high where Chromium 158.0.8127.0 gives `10px`, and a table holding one
line of text with `height: 10px` was `10px` high where Chromium gives `20px`
— the row's own height, not the specified one. `width: 40px; height: 12px`
on an empty table was `40px × 0px` against `40px × 12px`. A generated box
with `display: table` was the same, because `layout_table` is the path both
take.

## What it was

`LayoutBox::layout_table` in `src/layout/FloatTableLayout.cpp` had two
branches, and each dropped the specified height in a different way. A table
with no rows returned early after setting the content height to the height
of its captions alone, so an empty table had nothing to set a height from.
A table with a grid set its content height to the specified height exactly
when there was one, and to the grid's own height otherwise, so a specified
height compressed the rows region instead of raising it.

CSS 2.1 §17.5.3 makes the specified height a floor — the table's height is the
greater of it and the minimum its rows need — and §17.6.2 puts the table box
inside the table wrapper box, which is what `getBoundingClientRect()` reports.
The engine's two branches read §17.5.3 as an exact height in one and as an
absent property in the other.

The measurements, on a page of 300px-wide blocks with
`body { margin: 0; font: 16px/20px monospace }` and `table { border-spacing:
0 }`, against Chromium 158.0.8127.0:

| table | Chromium | before | after |
| :--- | :--- | :--- | :--- |
| empty, `height: 10px` | `300px × 10px` | `300px × 0px` | `300px × 10px` |
| empty, `width: 40px; height: 12px` | `40px × 12px` | `40px × 0px` | `40px × 12px` |
| one row of `x`, `height: 10px` | `9.64px × 20px` | `9.63px × 10px` | `9.63px × 20px` |
| two rows, `height: 10px` | `9.64px × 40px` | `9.63px × 10px` | `9.63px × 40px` |
| one row, no `height` (control) | `9.64px × 20px` | `9.63px × 20px` | `9.63px × 20px` |
| empty, `height: 10px; box-sizing: border-box; padding: 4px` | `300px × 10px` | `300px × 10px` | `300px × 10px` |

The last row is the control for the border-box half: the padding was already
subtracted from the specified height, and the empty-grid branch kept that
value only because there were no captions to add to it.

## What closed it

Phase 1113
(`docs/phases/1113-a-table-boxs-height-is-a-minimum-over-its-rows.md`) made
the specified height a floor in both branches. The empty-grid branch now
keeps the greater of the captions' height and the specified height (less
the vertical padding for `border-box`), and the height section starts from
the rows region the grid already measured and raises it to the specified
height instead of replacing it. A `height: 0` table now measures its rows,
which is the floor reading of §17.5.3.

`tests/suites/1113-table-box-height.cpp` asserts the six rows above with a
0.01px tolerance; it fails on `main`'s table code at the first assertion and
passes with the change. The same suite passes in the sanitizer build, and the
whole suite is green (1006 suites, 114 cross-origin checks).
