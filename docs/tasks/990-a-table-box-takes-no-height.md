# A table box's `height` is not laid out: an empty table with `height: 10px` is `0px` high, and one with a line is `10px` where Chromium has `20px`

**Done in Phase 1113** (`docs/phases/1113-a-table-boxs-height-is-a-minimum-over-its-rows.md`).

An empty `display: table` with `height: 10px` was `0px` high where Chromium
158.0.8127.0 gives `10px`; with `width: 40px; height: 12px` it was
`40px × 0px` against `40px × 12px`; with the text `x` in it it was `9.63px`
by `10px` against `9.64px` by `20px`; an empty table with `padding: 4px` and
`border: 1px solid` was `300px × 10px` against `10px × 10px`; a generated
box with `display: table` was the same, and
`getComputedStyle(el, "::before")` answered `table`, `0px`, `10px` in both.
The table's height was the `height` it was given, not the least its cells
need. Measured on 11 December 2026 on this pull request's head and on
`main`.

`layout_table` now treats the specified height as a floor in both of its
branches: an empty grid keeps the greater of the captions' height and the
specified height, and a grid raises the rows region it already measured to
the specified height instead of replacing it. The border-box padding is
still subtracted before the floor is applied, so an outer `height: 10px` with
`padding: 4px` stays 10px high.

## Files

`src/layout/FloatTableLayout.cpp` (`layout_table`), `tests/suites/1113-table-box-height.cpp`

## Described in

CSS 2.1 §17.5.3 (the height of a table is the least its cells need; a `height`
on the table is a minimum) and §17.6.2 (the table box inside the table wrapper
box);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the landing session's page of 10 December, whose box `::before table,
content '' height 10` gives a host `20px` high where Chromium has `30px`. A
generated `::before` with `display: table` goes through the same
`layout_table`, so the fix covers it; `getComputedStyle(el, "::before")`
still answers `table`, `0px`, `10px` in both, which is the computed style the
generated box is laid out with.
