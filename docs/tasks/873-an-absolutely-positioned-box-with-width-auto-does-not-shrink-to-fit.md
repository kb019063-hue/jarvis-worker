# An absolutely positioned box with `width: auto` is as wide as its containing block

**Done in Phase 887** ([phase](docs/phases/887-abspos-auto-width-shrinks-to-fit.md),
[finding](docs/findings/887-solving-an-auto-width-after-laying-out-its-children.md)).

CSS 2.1 §10.3.7: an absolutely positioned box with `width: auto` and `left`
or `right` `auto` is as wide as its content needs (shrink-to-fit). Here it
took the whole width of its containing block. Measured on 7 December 2026 by
the landing session, `main` at `966c74d`, in a `position: relative` block 784px
wide, the text `short` in 16px monospace (48.16px with `body{margin:8px}`,
48.17px with `margin:0`), with the Phase 887 column re-measured against
Chromium 158 on 7 December 2026:

| the box | before (`main` `112d2156`) | by the standard | Phase 887 |
| :--- | :--- | :--- | :--- |
| `position:absolute` | 784 | 48.17 | 48.17 (0.000px diff) |
| `position:absolute; left:10px` | 784 | 48.17 | 48.17 (0.000px diff) |
| `position:absolute; left:10px; right:10px` | 764 | 764 | 764 (0.000px diff) |
| `position:absolute`, text longer than its 200px containing block | 200 | 200 | 200 (0.000px diff) |
| `float:left`, for comparison | 48.17 | 48.17 | 48.17 (0.000px diff) |

A background or a border showed it: a tooltip or a menu with a background was a
band across the page. A `left:20px; right:30px` box also laid out a `width:50%`
child at 142px (half of `cb.width - insets` before padding) instead of 117px
(half of its solved 234px content width).

**What Phase 887 did:** `resolve_out_of_flow_positions` resolves percentages
and edges against the containing block (`width_basis_override = cb.width`)
first, solves the §10.3.7 width (shrink-to-fit, or `left`+`right` stretch) and
auto margins *before* calling `box->layout(layout_width, cb.height)`, and
`layout_block` skips §10.3.3 in-flow auto-margin expansion for out-of-flow
boxes. `FloatTableLayout.cpp` skips out-of-flow children in `min_content_width`,
takes `max` rather than `+` for adjacent atomic inlines, and measures
horizontal flex rows across their items (nowrap sum / wrap largest item).
`tests/reference/corpus/abspos-auto-width.html` went from 25 of 54 boxes
disagreeing (worst 284.000px) to 0 of 54 (`max_dev: 0.0`); the whole corpus is
32 pages, 274 boxes, 0 disagree.

**Still open:** replaced absolutely positioned boxes (§10.3.8) keep their own
sizing path, and an out-of-flow `<span style="position:absolute">` around a
block child is not blockified per §9.7 and loses its box — filed by Phase 887
as [An out-of-flow `display: inline` element is not blockified and loses its
box around blocks](887-out-of-flow-inline-boxes-are-not-blockified.md).

## Files

- `src/layout/LayoutBox.cpp`: `resolve_out_of_flow_positions`, `layout_block`.
- `src/layout/FloatTableLayout.cpp`: `min_content_width`, `max_content_width`.
- `tests/suites/887-abspos-auto-width-shrinks-to-fit.cpp`, `tests/reference/corpus/abspos-auto-width.html`.

## Described in

- `docs/phases/887-abspos-auto-width-shrinks-to-fit.md`
- `docs/findings/887-solving-an-auto-width-after-laying-out-its-children.md`
- `docs/phases/774-an-absolutely-positioned-box-with-no-offsets-takes-its-static-position.md`,
  "What is still open", the second paragraph.

## Note

Named by Phase 774 on 4 December 2026, which wrote no row for it; measured
again and written down by the landing session on 7 December; implemented by
Phase 887 on 7 December.
