# An absolutely positioned box with `width: auto` is as wide as its containing block

CSS 2.1 §10.3.7: an absolutely positioned box with `width: auto` and `left`
or `right` `auto` is as wide as its content needs (shrink-to-fit). Here it
takes the whole width of its containing block. Measured on 7 December 2026 by
the landing session, `main` at `966c74d`, in a `position: relative` block 784px
wide, the text `short` in 16px monospace (48.16px):

| the box | its width | by the standard |
| :--- | :--- | :--- |
| `position:absolute` | 784 | 48.16 |
| `position:absolute; left:10px` | 784 | 48.16 |
| `position:absolute; left:10px; right:10px` | 764 | 764 |
| `position:absolute`, text longer than its 200px containing block | 200 | 200 |
| `float:left`, for comparison | 48.16 | 48.16 |

A background or a border shows it: a tooltip or a menu with a background is a
band across the page.

**Still open:** the first two rows of the table. A float already shrinks to
fit, so the measure is there.

## Files

- `src/layout/LayoutBox.cpp`: `resolve_out_of_flow_positions`. Phase 774's
  write-up: `box->layout(cb.width, cb.height)` is called with the containing
  block's width as the available width, where a box that solves its own width
  needs `width_fit_content`.

## Described in

- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
  "What is still open", the second paragraph.

## Note

Named by Phase 774 on 4 December 2026, which wrote no row for it; measured
again and written down by the landing session on 7 December.
