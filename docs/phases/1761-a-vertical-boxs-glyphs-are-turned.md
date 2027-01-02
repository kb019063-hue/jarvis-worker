# Phase 1761: a vertical box's glyphs are turned

Phase 1733 made the lines of a box in a vertical writing mode columns: the right
length down the page, placed at the block-start edge, the box's two sizes taken
from them. It left the glyphs alone, and the painter draws every run to the right
from the fragment's place, so the text of those columns was painted across them
and out of the box — geometry right, pixels wrong.

This is the turn. In the mode a run's advance is down the page, and each glyph is
drawn a quarter turn clockwise about the run's baseline, its ascent facing right
(CSS Writing Modes 3 §5.1, §2.1).

## The turn is exact, and that is the point

The glyph a run draws is a coverage mask. Turned, the same mask is read at
`(r, c)` where the upright run reads `(c, r)` — the glyph's left edge becomes its
top and its width the distance down the page — so nothing is re-rasterized and no
glyph is a different bitmap. A single `l`, whose ink is 7 by 13 upright, is 13 by
7 turned, and the suite asserts exactly that transposition; `abc`, which is 26 by
13 upright, is 13 by 26 turned.

| page, `font: 16px/20px monospace` | ink upright | ink turned |
| --- | --- | --- |
| `l` | 7 wide, 13 tall | 13 wide, 7 tall |
| `abc` | 26 wide, 13 tall | 13 wide, 26 tall |

## Where the baseline stands

A turned run needs the other of its two edges: `top_x` becomes the line's
**ascent edge**, the side the baseline is measured back from, so the baseline
stands at `top_x - baseline_offset` — the same `baseline_offset` the horizontal
run measures its baseline up from its line's top with. In a column that puts the
glyph's ascent on the right and its descent on the left, which is what a quarter
turn clockwise of an upright glyph does, and it is why both `vertical-rl` and
`vertical-lr` turn the same way: the mode decides which side the columns stack
on, not which way a glyph faces.

`abc` in `vertical-rl`, Chromium 158.0.8127.0 against this engine: the box is
20 by 28.91 and the browser's text rect `1,0,19,28.91`, one `line-height` thick
and one run long. The ink painted here is `5,1` to `18,27`: inside that rect,
the run's length down the page matching it to the pixel, and the ink's 13 by 26
the upright ink's 26 by 13.

## The change

- **`DrawTextCommand`** carries `runs_down`, set by
  `fragment_text_command` (and by the `background-clip: text` mask's own
  collector, so the mask is the run it masks) from the fragment's
  `writing-mode`. In the mode the command's `position.x` is the column's far
  side — `frag.rect.x + frag.rect.width`, the ascent edge — and its `position.y`
  the run's start down the page.
- **`FontRenderer::draw_text`** takes the flag. The pen accumulates the same
  advances from `top_y`; each glyph's mask is emitted at
  `(apex_x - (across + r), along + c)`, `across` the glyph's distance above the
  baseline and `along` its distance down the page. Synthetic bold widens along
  the advance, which in the mode is the page's vertical axis.
- **The layout bug this found**: Phase 1733's placement pass treated every
  fragment with a `box` as an atomic inline-level box, and a **text** fragment
  has one too — its `TextBox` — so the column's x was set but the advance was
  never swapped into the fragment's height. Painting through the fragment then
  put the run at `x + width`, the run's length into the box rather than its
  thickness, which is how it was found: the columns were right and the paint
  started 28.9px into a 20px box. Atomic inline boxes are now told apart by
  `is_atomic_inline()`, and text fragments take the swap.

## What this phase does not do

`text-orientation: upright` (Latin stacked in 19px em boxes rather than turned),
`text-combine-upright`, an atomic inline box's own inline size in a column, the
selection and `Range` rects (which still report the horizontal run's width and
height), `vertical-align`, floats and bidi across columns, and the modes'
painters for backgrounds, borders and decorations inside a line — a fragment's
`background` still paints its horizontal content area. The `sideways-` modes and
the SVG `tb` spelling have no layout at all.

## Files

`include/litebird/render/FontRenderer.hpp` and `src/render/FontRenderer.cpp` — the
`runs_down` parameter and the turned emit; `include/litebird/render/PaintCommand.hpp`
— the field; `src/render/PaintCommand.cpp` — `runs_down_in`, the command's
position in the mode, and the mask's copy of it; `src/render/BitmapRenderer.cpp` —
the two call sites; `src/layout/LayoutBox.cpp` — the atomic-inline fix in the
column pass.

`tests/suites/1761-a-vertical-boxs-glyphs-are-turned.cpp` — the transposition of
`l` and `abc` in both modes, the column bounds of an eight-column box, and the
command's `runs_down` and ascent edge.
