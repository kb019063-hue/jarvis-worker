# An `inline-flex` box is aligned by its last item's baseline, not its first's

A line that holds an `inline-flex` box is aligned on the box's baseline. The
engine takes that baseline from the box's **last** item's first line, where
the browser takes it from the **first** item (CSS Flexbox 1 §8.5: a row flex
container's first main-axis baseline is the alignment baseline of its first
flex item, when no item participates in baseline alignment). The box's own
rectangle is the same in both, so the error shows as the height of the line,
and of every line after it.

Measured on 28 December 2026 against Chromium 158.0.8127.0, `font: 16px/20px
serif` in the block, `<div style="display:inline-flex">` holding two spans:

| the items, in order | the next block starts at (Chromium 158) | the engine |
| :--- | :--- | :--- |
| `<span style="font-size:30px">a</span><span>b</span>` | 25 | 20 |
| `<span>b</span><span style="font-size:30px">a</span>` | 20 | 25 |

The box is 20px high in every case, in both. The first item's baseline sits
about 20px below the top of a 30px font with a 20px line, which is what makes
the line 25px high in Chromium. A single item is right (`<div style=
"font-size:30px">a</div>` is 25 in both), and an `inline-block` with the same
spans is right too (25 in both).

## Files

`src/layout/LayoutBox.cpp` (`inline_block_baseline`, and `first_line_in_flow`
beside `last_line_in_flow`), `tests/suites/`

## Described in

CSS Flexbox 1 §8.5 (the flex container's baseline); CSS 2.1 §10.8.1 (the
baseline of an inline-level box);
[`docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md`](1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md),
whose baseline Phase 1158 gave an `inline-flex` box

## Note

Found while probing the remainder of row 1151, two inline items of an
`inline-flex` in a line. Phase 1546 changes the baseline and nothing else; the
pieces it leaves are named in its finding. `order` is parsed and not applied by layout, so the
first item here is the first in document order, as the engine lays items out.
`inline-grid` has the same shape of question (the first item of a grid's
first row) and is not in this task.
