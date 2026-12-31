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

`src/layout/LayoutBox.cpp` (`inline_block_baseline`, `first_line_in_flow` beside
`last_line_in_flow`), `src/css/StyleResolver.cpp` and
`include/litebird/css/StyleResolver.hpp` (`order` and `align-self: baseline` read as
values, not placed), `tests/suites/`

## Described in

CSS Flexbox 1 §8.5 (the flex container's baseline); CSS 2.1 §10.8.1 (the
baseline of an inline-level box);
[`docs/tasks/1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md`](1151-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md),
whose baseline Phase 1158 gave an `inline-flex` box

## Note

The landing session's trial of the first version (Virel, 28 December 2026) found three
cases that `main` answered as the browser does and the first version did not: `order`,
`row-reverse`, and a sibling with `align-self: baseline`. The second version reads those
three values for the choice of baseline. It does not place items by them, which is
[the task](1546-a-flex-containers-order-and-baseline-alignment-are-not-placed.md)'s
work; this phase changes the baseline and what it reads, nothing else.
