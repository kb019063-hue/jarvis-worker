# In an `rtl` container a narrower block stands at the left, and a table's columns run left to right

CSS 2.1 §10.3.3: when a block's width and margins do not fill its containing
block, one margin gives. In `ltr` it is the right one; in `rtl` it is the left
one, so the block stands at the right. Measured on 7 December 2026 by the
landing session, `main` at `966c74d`, in a body 784px wide that starts at x 8:

| the page | x here | by the standard |
| :--- | :--- | :--- |
| `<div dir=rtl><div style="width:50px">` | 8 | 742 |
| `<div style="direction:rtl"><div style="width:50px">` | 8 | 742 |
| the same with `margin-left:20px; margin-right:30px` | 28 | 712 |
| `<table dir=rtl>`, two cells 50px wide: the first, the second | 8, 58 | 58, 8 |
| text in `<div dir=rtl>`, for comparison | 763.1 | 763.1 |
| an inline-block, a `float:right`, for comparison | 742 | 742 |

Text, inline blocks and floats follow the direction; a block of the flow and
a table's columns do not. A Hebrew or Arabic page with a column narrower than
the window has it on the wrong side.

**Still open:** the first four rows of the table.

## Files

- `src/layout/LayoutBox.cpp`: the horizontal equation of a block in the flow,
  and the order in which a table's columns are placed.

## Described in

- Nowhere yet.

## Note

Found by the landing session on 7 December 2026 while it tried #789 with a box
in an `rtl` block.
