# The layout does not read `writing-mode`: a `vertical-rl` block is laid out as a horizontal one

**Still open:** `<div style="writing-mode:vertical-rl">host</div>` in a block
300px wide with `font: 16px/20px monospace` is `300px` by `20px` in the engine
and `20px` by `48.17px` in Chromium 158.0.8127.0 with
`::before { content: "x"; display: inline }`, and `300px` by `40px` against
`40px` by `38.53px` with `display: block`: the block axis runs top to bottom
and the text runs left to right, where in `vertical-rl` the block axis runs
right to left and the text runs top to bottom. `layout_block`, `layout_flex`,
`layout_grid` and the inline formatting context never read `writing_mode`;
`getComputedStyle` answers `vertical-rl`. 1,639 of that host's 2,352 lines on
the widened page of 11 December differ from Chromium, on `main` as here.
Measured on 11 December 2026.

This pull request mends one thing in it: a block's `margin-top` and
`margin-bottom` are the inline-start and inline-end margins in a vertical
writing mode and do not collapse (CSS Writing Modes 3 §7.1, CSS 2.1 §8.3.1).

**The block axis is mended in Phase 1610**
([phase](../phases/1610-a-vertical-box-stacks-its-block-boxes-from-the-right.md),
[finding](../findings/1610-the-flow-ran-down-the-page-in-both-writing-modes.md)):
a box in `vertical-rl` stacks the block boxes of its flow from its right edge,
`vertical-lr` from its left, and each of them at the box's inline start — for a
box that states both of its sizes and holds no float, whose horizontal margins
are no longer solved as the inline axis's (`auto` is 0 and no leftover is
taken). Eight hosts agree with Chromium 158, a 40px and a 30px box in a 300px
`vertical-rl` box at `260,0` and `230,0`. What that leaves, and this row still
holds, is the rest of the gap above: a box in the mode whose block size is
`auto` (it takes its containing block's width where Chromium shrinks to its
content), the lines of a box in the mode (still horizontal, so the box's inline
size is its text's width), the painter's orientation, floats, and the
`sideways-` and `tb` spellings.

**The box's own sizes are mended in Phase 1648**
([phase](../phases/1648-a-vertical-boxs-size-is-its-content.md),
[finding](../findings/1648-a-vertical-box-was-as-wide-as-its-parent.md)): in the
mode an `auto` `width` — the block size — is the sum of the children's margin
boxes across the page, an `auto` `height` the tallest of them, both inside the
`min-width`/`max-width` bounds, and the box's own horizontal margins are solved
for `auto` only, so a stated pair keeps its lengths and `margin: 0 auto` centres
it. Twelve hosts agree with Chromium 158, a `vertical-rl` div holding one 40 by
20 box at `40x20` where it was `800x20`. What that leaves, and this row still
holds: the lines of a box in the mode that holds text (the inline formatting
context and the painter, one phase each), floats inside the mode, the
`sideways-` and `tb` spellings, and an inline size that should fill a definite
containing block.

## Files

`src/layout/LayoutBox.cpp` (`layout_block`, `layout_flex`, `layout_grid`,
`layout_inline_formatting_context`), `src/layout/LayoutTree.cpp`,
`src/layout/FloatTableLayout.cpp` (the intrinsic sizes), `tests/suites/`

## Described in

CSS Writing Modes 3 §7.1 (the flow-relative directions), §2.1 (the
`vertical-rl` and `vertical-lr` writing modes);
[`getComputedStyle` answers a generated box's used size where the layout decides it](930-a-generated-boxs-used-size-is-not-answered-where-the-layout-decides-it.md);
[an absolutely positioned box with no inset across a `vertical-rl` block starts at the left](935-an-absolutely-positioned-box-in-a-vertical-rl-block-starts-at-the-left.md);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the widened page of 11 December, whose `writing-mode` host the
landing session asked for. It is the widest thing the page shows: no layout
function has a vertical mode, so the row is where a phase of its own starts,
not something this task's mend can carry. What a vertical layout needs
first: the inline size and the block size of every box swapped in the
intrinsic sizes and in the layout, the block direction from the right, and
the line boxes stacked right to left.
