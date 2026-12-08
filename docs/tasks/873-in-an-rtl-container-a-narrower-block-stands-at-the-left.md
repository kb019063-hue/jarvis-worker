# In an `rtl` container a narrower block stands at the left, and a table's columns run left to right

CSS 2.1 §10.3.3: when a block's width and margins do not fill its containing
block, one margin gives. In `ltr` it is the right one; in `rtl` it is the left
one, so the block stands at the right. Measured before this fix in a body
784px wide that starts at x=8:

| the page | x before | by the standard |
| :--- | :--- | :--- |
| `<div dir=rtl><div style="width:50px">` | 8 | 742 |
| `<div style="direction:rtl"><div style="width:50px">` | 8 | 742 |
| the same with `margin-left:20px; margin-right:30px` | 28 | 712 |
| `<table dir=rtl>`, two cells 50px wide: the first, the second | 8, 58 | 58, 8 |
| text in `<div dir=rtl>`, for comparison | 763.1 | 763.1 |
| an inline-block, a `float:right`, for comparison | 742 | 742 |

Text, inline blocks and floats followed direction; a block of the flow and a
table's columns did not. A Hebrew or Arabic page with a column narrower than
the window had it on the wrong side.

**Done in Phase 929** ([phase](../phases/929-rtl-block-equations-and-table-columns.md),
[finding](../findings/929-the-rtl-block-equation-and-table-grid-were-left-to-right.md)):
the CSS 2.1 block equation now assigns the discrepancy to the containing
block's direction (not the child's), and RTL table columns are placed from
right to left in source order. The regression suite covers `dir=rtl`, CSS
`direction:rtl`, fixed margins, a child with its own LTR direction, a spanning
cell, LTR controls and collapsed RTL border edges. `make -j2 suite
SUITE=tests/suites/929-rtl-block-equation-and-table-direction.cpp` → **1 suite
passed**; `make -j2 reference-diff` → **34 pages, 293 boxes, 0 disagreements**
with Chromium 158.0.8127.0. The reference page measures the block at x=742 and
x=712 and, with 2px table spacing, the RTL source cells at x=62 and x=10 (the
zero-spacing positions in the table above are x=58 and x=8).

**Still open:** nothing from this row. A separate wide-caption auto-sizing
difference found while verifying is tracked in [its own task](929-an-explicit-caption-widens-the-table-wrapper-but-not-the-grid.md).

## Files

- `src/layout/LayoutBox.cpp`: the horizontal equation of an in-flow block.
- `src/layout/FloatTableLayout.cpp`: RTL table grid and collapsed-border edges.
- `tests/suites/929-rtl-block-equation-and-table-direction.cpp`.
- `tests/reference/corpus/rtl-block-margin-equation.html` and
  `rtl-table-column-order.html`, with their page metadata and ledger.

## Described in

- [Phase 929](../phases/929-rtl-block-equations-and-table-columns.md),
  [finding 929](../findings/929-the-rtl-block-equation-and-table-grid-were-left-to-right.md),
  CSS 2.1 §10.3.3, §17.5.2 and §17.6.2.1.

## Note

Found by the landing session while trying #789 with a box in an `rtl` block.
The initial measurement is retained above; the task is no longer open.
