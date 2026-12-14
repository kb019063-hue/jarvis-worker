# A table box's `height` is not laid out: an empty table with `height: 10px` is `0px` high, and one with a line is `10px` where Chromium has `20px`

**Still open:** `<div style="display:table;height:10px"></div>` in
`font: 16px/20px monospace` is `300px` by `0px` in the engine and `0px` by
`10px` in Chromium 158.0.8127.0; with `width:40px;height:12px`, `40px` by `0px`
against `40px` by `12px`; with the text `x` in it, `9.63px` by `10px` against
`9.64px` by `20px` — the table's height is the `height` it was given and not
the least its cells need. An empty table with `padding: 4px` and
`border: 1px solid` is `300px` by `10px` against `10px` by `10px`. A generated
box with `display: table` is the same, and
`getComputedStyle(el, "::before")` answers `table`, `0px`, `10px` in both.
Measured on 11 December 2026 on this pull request's head and on `main`.

## Files

`src/layout/FloatTableLayout.cpp` (`layout_table`), `tests/suites/`

## Described in

CSS 2.1 §17.5.3 (the height of a table is the least its cells need; a `height`
on the table is a minimum) and §17.6.2 (the table box inside the table wrapper
box);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the landing session's page of 10 December, whose box `::before table,
content '' height 10` gives a host `20px` high where Chromium has `30px`. It is
wrong on `main` as here, on a real table as on a generated one.
