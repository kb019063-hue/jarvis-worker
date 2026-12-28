# A `position: relative` floated box or inline box is not moved by `left` and `top`

Found by Whimbrel on 16 December 2026 while measuring Phase 1156 (an
absolutely positioned box keeps its float; pull request 1156), on a page of
its own making. `main` at `97d3ec4` and that pull request's head answer
alike, so it is older than both.

CSS 2.1 §9.4.3: a relatively positioned box is laid out where the flow puts
it and is then moved by `left`/`right` and `top`/`bottom`. The engine moves
a block-level box that way, and does not move a floated box or an inline
box. In Chromium 158, each case in a 400×80 box at the origin of its own
coordinates, `font: 16px/20px monospace`:

| the box | Chromium 158: its left, top | here |
| :--- | :--- | :--- |
| `<div style="position:relative;left:300px;top:40px;width:40px;height:30px">` | 300, 40 | 300, 40 |
| `<span style="position:relative;float:left;left:300px;top:40px;width:40px;height:30px">` | 300, 40 | 0, 0 |
| `<span style="position:relative;left:300px;top:40px">rel</span>` | 300, 40 | 0, 0 |

`--dump-layout` has the floated box at `x=0 y=80` in a host that is at y=80,
and the inline box at `x=0 y=240` in a host that is at y=240: the layout
does not move either. The word beside the float stays at 40 in both, as the
browser has it.

**Done in Phase 1175** ([phase](../phases/1175-relative-float-and-inline-insets.md),
[finding](../findings/1175-a-relative-box-keeps-its-flow-place.md)): the
relative insets now move a floated box after it is placed and its band made
(both of the engine's float branches), and the fragments of an inline box,
after the line's alignment and bidi rewriting and before an inline-block takes
its place from its fragment. The row's block case, the flow's place of either
box, and every word beside them are as they were.

**Still open:** the row's two boxes — the float and the inline box — are the
browser's now. Two gaps of the same rule are not, and this phase did not touch
them:

- a relatively positioned **inline-block** is not moved by its own insets:
  `<span style="position:relative;display:inline-block;left:50px">` reads 0
  where §9.4.3 says 50, because its place is set by the block path, which
  never sees the fragment the offset is applied to here;
- an inline box's **vertical** padding and border do not reach its rectangle:
  a span with `padding: 3px; border: 2px solid` in a 20px line reads 38.90 by
  20, the horizontal edges counting and the vertical ones not.

**Done in Phase 1269** ([phase](../phases/1269-a-relative-inline-block-takes-its-own-insets.md),
[finding](../findings/1269-the-inline-block-kept-the-lines-place.md)): the
inline-block takes its own insets in the pass that gives it its place — the
atomic-inline placement of `layout_inline_formatting_context` — where
`left: 50px` read `0` and reads `50`, `10%` of a 400px block `40`, `right:
30px` `-30`, and a relative span's `20` beside the box's `30` adds to `50`, as
Chromium 158.0.8127.0 has all four. The second gap of the list is already the
browser's on this head: a span with `padding: 3px; border: 2px solid` in a
20px line reads `29.27 by 29` at `y=15` in both engines, mended by the
fragment geometry the phases after 1175 landed, and nothing in Phase 1269
touches it. The row's block, float and inline cases, the flow's place of each
box, and every word beside them are as they were.

## Files

`src/layout/LayoutBox.cpp`: the places that add the relative offset (the
block child's, the flex item's, the grid item's and one more, lines 1410,
2078, 2258 and 2842 on `main` at `97d3ec4`) and `layout_float`, which has
none.

## Described in

`docs/phases/1156-an-absolutely-positioned-box-has-no-float.md`, "What is
still open", and `docs/phases/1175-relative-float-and-inline-insets.md`.

## Note

Found on the probe page of Phase 1156. That phase's suite asserts the
computed `float` of a `position: relative` box (`left`), and nothing of its
place.
