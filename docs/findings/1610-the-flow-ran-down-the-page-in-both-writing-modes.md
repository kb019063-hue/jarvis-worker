# Finding 1610 — the flow ran down the page in both writing modes

Status: **open in part**. Phase 1610
(`docs/phases/1610-a-vertical-box-stacks-its-block-boxes-from-the-right.md`)
takes the first piece of row
[990](../../docs/tasks/990-the-layout-does-not-read-writing-mode.md): where a box
in a vertical writing mode puts the block boxes of its flow. The row is not
closed — the inline formatting context, the text of such a box and the painter
still run along the horizontal axis.

## What it was

No function in `src/layout/` read `style.writing_mode` except where an earlier
phase had patched one consequence of it: the quirks-mode paragraph margin that a
vertical mode puts on the other axis, the top and bottom margins of a box in the
mode that do not collapse (both of them row 990's own earlier mend, whose text
describes them), and the static position of an absolutely positioned box (row
935). The block algorithm itself stacked every child down the page and left every
child at the left edge, whatever the writing mode said, so:

| page (Chromium 158.0.8127.0) | Chromium | this engine before |
| --- | --- | --- |
| 300 by 100 `vertical-rl` box, children 40 by 20 then 30 by 10 | `260,0` and `230,0` | `0,0` and `0,20` |
| 300 by 100 `vertical-lr` box, the same two children | `0,0` and `40,0` | `0,0` and `0,20` |
| a 40 by 20 box with `margin: 10px` in it | `250,10` | `10,0` |
| a 40 by 20 box with `margin-left/right: auto` in it | `260,0`, used margins `0px` | `130,0`, used margins `130px` each |
| a 40 by 20 box with 5px padding and a 2px border in it | `246,0`, 54 by 34 | `0,0` |

The third row is the missing cursor's: with no block axis to walk, a block-start
margin had nothing to hold the box off from. The fourth is a second mistake of
its own — `margin-left` and `margin-right` were solved as the *inline* axis's
margins against the containing block, CSS 2.1 §10.3.3's equation, where in a
vertical mode they are the *block* axis's margins, which that equation does not
touch (CSS Writing Modes 3 §7.1). So an `auto` pair centred a box that the
writing mode had already placed, and a 40px box in a 300px box was given 260 of
margin on the side it should have been flush with.

## What closed it, and what did not

`layout_block` now finishes by placing the in-flow block boxes of a box in
`vertical-rl` from its right edge and in `vertical-lr` from its left, at the
box's inline start, advancing a cursor across by each child's margin box
(`block_axis_vertical`, `block_start_is_right`). The horizontal margin equation
and the auto-margin solve step aside when the parent is in one of the two modes,
so both margins keep the values the page declared.

That covers a box in the mode that states both of its sizes and holds no float.
Still open, and each one a phase of its own:

- **A box in the mode whose block size is `auto`** takes the width its containing
  block gives it — 800 for a `vertical-rl` div in an 800px body — where Chromium
  shrinks it to its content, 40.
- **The lines of a box in the mode that holds text.** The inline formatting
  context still sets them along the horizontal axis, so the box's inline size is
  its text's width rather than its height, and its lines stack downward rather
  than rightward.
- **The painter.** `DrawTextCommand` carries no orientation, and the glyphs of a
  vertical run are drawn left to right from the run's position.
- **Floats, `sideways-rl`/`sideways-lr`,** and the SVG `tb`/`tb-rl` spellings.
