# A table wraps a block-level child and its raw text in one anonymous cell

**Still open:** `<div style="display:table"><i style="display:block">x</i>one</div>`
with `font: 10px/12px monospace` is `16.5px` wide in the engine and
`18.0625px` in Chromium 158.0.8127.0 — `6.03125px` and `12.03125px` side by
side: Chromium gives the block and the text a cell each of one anonymous
row, and the engine wraps both in one anonymous cell, where the text's line
(`18.0615px`) is wider than the cell. Measured on 9 December 2026 on the
merge base `a7a3bcee`.

The table parent of a block-level generated box is laid out so.

## Files

`src/layout/LayoutTree.cpp` (`normalize_table_children`),
`src/layout/FloatTableLayout.cpp`, `tests/suites/`

## Described in

CSS 2.1 §17.2.1 (anonymous table objects);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the table parent of a block-level generated box. Start from
the anonymous row `normalize_table_children` makes for a child that is not
a proper table child, and from what it does with the raw text beside it.
