# A float, a box with `overflow` other than `visible` and an inline-block grow to their lowest float although they have a height of their own

Found by Whimbrel on 16 December 2026 while measuring Phase 1156 (an
absolutely positioned box keeps its float; pull request 1156). `main` at
`97d3ec4` and that pull request's head answer alike for the boxes below.

CSS 2.1 §10.6.3, §10.6.5 and §10.6.6: a box whose height is not `auto` is
that high, and a float inside it overflows. The engine grows every block
formatting context to its lowest float, whatever its height. In Chromium
158, each box 200px wide around a 40×30 float:

| the box | Chromium 158: its height | here |
| :--- | ---: | ---: |
| `float: left; height: 10px` | 10 | 30 |
| `float: left; height: 10px`, a word after the float | 10 | 30 |
| `overflow: hidden; height: 10px` | 10 | 30 |
| `display: inline-block; height: 10px` | 10 | 30 |
| `width: 200px; height: 10px`, in flow, no block formatting context | 10 | 10 |
| `float: left; min-height: 10px` | 30 | 30 |

Phase 1156 made an out-of-flow box keep a height of its own; these boxes
were left as `main` has them.

**Still open:** the three boxes with `height: 10px`.

## Files

`src/layout/LayoutBox.cpp`: "A block formatting context contains its
floats: grow to the lowest one", which asks `establishes_bfc()` and not the
height.

## Described in

`docs/phases/1156-an-absolutely-positioned-box-has-no-float.md`, "What is
still open".

## Note

Phase 1156 changed that line for an out-of-flow box only, which is what its
task needed; it ran the landing session's pages `gb` and `gp` and its own
`pr` with the narrower rule, and mended no line of `gb` and 80 of `gp` with
none lost. A change for every box is this row's to make and to measure.
