# Finding 1761 — a vertical box's text was painted across its column

Status: **open in part**. Phase 1761
(`docs/phases/1761-a-vertical-boxs-glyphs-are-turned.md`) takes the second step of
row [1669](../../docs/tasks/1669-the-lines-of-a-vertical-box-run-across-the-page.md)
— itself split from row
[990](../../docs/tasks/990-the-layout-does-not-read-writing-mode.md) — after Phase
1733 placed the columns. What the row still holds: `text-orientation: upright`,
`text-combine-upright`, atomic inline boxes in a column, the selection's rects,
`vertical-align`, floats and bidi across columns, and the inline painters
(background, border, decoration) of a fragment.

## What it was

`FontRenderer::draw_text` had one direction: every run's pen ran to the right
from the fragment's place, and `DrawTextCommand` carried no orientation at all.
Phase 1733 gave a box in a vertical writing mode columns — `abc` a 20-wide, 28.9-
long column instead of an 800-wide line — and the painter then drew that run to
the right from the column's start, so the text was painted across the column,
over its neighbours and out of the box. The geometry was right and the pixels
were wrong, which is exactly the split the row predicted it would have to take in
two goes.

Finding the second half also found a mistake in the first: the column pass treated
every fragment with a `box` as an atomic inline-level box, and a text fragment has
one too (its `TextBox`), so a text fragment's advance was never swapped into its
height and the paint began at `x + width` — 28.9px into a 20px box.

## What closed it

The turn. A run of the mode now says `runs_down` on its paint command, its
`position.x` is the column's far side — the ascent edge its baseline is measured
back from — and `draw_text` emits each glyph's coverage mask read at `(r, c)`
instead of `(c, r)`: the exact transpose, so a turned glyph is the upright one,
not another bitmap. The pen advances from the run's top down the page by the
advances layout measured with.

| glyph | ink upright | ink turned |
| --- | --- | --- |
| `l` | 7 wide, 13 tall | 13 wide, 7 tall |
| `abc` | 26 wide, 13 tall | 13 wide, 26 tall |

`abc` in `vertical-rl` paints inside its 20px column, from `5,1` to `18,27`:
Chromium 158.0.8127.0 gives the box 20 by 28.91 and the text rect `1,0,19,28.91`,
so the run's length matches the browser to the pixel and the ink is inside the
column it was given. A single `l` is the same glyph turned, and both modes turn it
the same way — the mode decides the side the columns stack on, not the way a
glyph faces.

## What it leaves

- **`text-orientation: upright`** — Latin stacked in em boxes rather than turned
  (`abc` is `20x57` in Chromium, three 19px boxes) — and `text-combine-upright`.
- **An atomic inline box in a column**: its own inline size in the mode and the
  thickness it asks of the line. The column pass keeps it at its own size and
  place and does not measure it along the page.
- **The selection and `Range` rects**: they follow the columns' x now, but still
  report the horizontal run's width and height.
- **The inline painters**: a fragment's background, border and decoration still
  paint the horizontal content area, drawn across the column.
- **`vertical-align`**, floats inside a column, bidi reordering across columns,
  and the `sideways-rl`/`sideways-lr` and SVG `tb` spellings, which have no layout
  at all.
