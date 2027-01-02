# The lines of a vertical box run across the page: the inline formatting context and the painter do not read `writing-mode`

**Still open:** a box in `vertical-rl` that holds text is laid out with its line
running left to right and its glyphs upright, where the line runs top to bottom
and each glyph a quarter turn clockwise (CSS Writing Modes 3 §5.1, §2.1). The
box is `800px` by `20px` in this engine and `20px` by `28.91px` in Chromium
158.0.8127.0 for `abc` in `font: 16px/20px monospace`, and `800px` by `60px`
against `160px` by `60px` for a long string under `height: 60px`, which is eight
columns of one line's thickness each, stacked from the right. Measured on
29 December 2026.

This is the second half of
[the layout does not read `writing-mode`](990-the-layout-does-not-read-writing-mode.md),
split out because it is not one phase: the block axis (Phase 1610) and a box's
own sizes (Phase 1648) are in, and what is left is the inline formatting context
together with the painter, which cannot be done apart — a line placed down the
page and drawn across it is worse than a line placed across it and drawn there.

## What Chromium answers

| page, `font: 16px/20px monospace` | Chromium 158.0.8127.0 | this engine |
| --- | --- | --- |
| `writing-mode: vertical-rl`, `abc` | `20x28.91`, scroll `20x29` | `800x20` |
| `writing-mode: vertical-rl; height: 60px`, a long string | `160x60` — eight 20px columns from the right | `800x60` |
| `writing-mode: vertical-lr; height: 60px`, the same | `160x60` — the columns from the left | `800x60` |
| `writing-mode: vertical-rl; text-orientation: upright`, `abc` | `20x57` — three 19px upright glyph boxes | `800x20` |

From those readings: a line's thickness is its `line-height` (20), the box's
block size (width) is the number of lines' thicknesses, the box's inline size
(height) is the longest line's advance, a Latin glyph advances down the page by
its horizontal advance (`abc` = 28.91) and is drawn a quarter turn clockwise,
and `text-orientation: upright` stacks each glyph in its own em box instead
(57 = 3 × 19).

## What a vertical inline formatting context needs, in the order it can be built

1. **One line, no wrapping: the column and the turn.** The line is placed at the
   block-start edge (the right in `vertical-rl`), a column one `line-height`
   thick; the run advances down the page; the box's inline size is that advance
   and its block size one line's thickness. The painter draws each glyph rotated
   a quarter turn clockwise — an exact rotation of the coverage mask, so
   `FontRenderer`'s glyph bitmaps are reused as they are. This is the phase to
   take first: it makes the row's headline case (`300x20` against `20x48.17`)
   whole in both geometry and pixels, and every later phase is a repetition or a
   refinement of it.
2. **Wrapping.** A definite inline size breaks the text into further columns,
   stacked from the right in `vertical-rl` and from the left in `vertical-lr`;
   the break opportunities are the same ones the horizontal context already
   finds, measured along the other axis.
3. **`text-orientation: upright`**, which stacks Latin in em boxes rather than
   turning it, and `text-combine-upright`.
4. **The inline context's other rules along the other axis:** `vertical-align`,
   floats inside the line, `line-height`'s leading split, `::first-line`, bidi
   reordering across columns, and the paint order of a line's fragments.

**The column is mended in Phase 1733**
([phase](../phases/1733-a-vertical-boxs-lines-are-columns.md),
[finding](../findings/1733-a-vertical-boxs-text-ran-across-the-page.md)): the
first of the four steps above. The room the lines break at is the box's inline
size — a stated `height`, unbounded when `auto` — and each line is placed as a
column at the block-start edge, the runs inside it advancing down the page, so
the box's inline size is the longest column and its block size the thickness of
all of them. Thirteen hosts agree with Chromium 158.0.8127.0: `abc` is `20x28.9`
against `20x28.91` (the face's advance, 0.004 a glyph), a long string under
`height: 60px` is `160x60` with its columns at 140, 120 and 100 from the right
edge, `vertical-lr` at 0, 20 and 40, and the breaks fall in Chromium's places.
What that leaves is the rest of the four: **the turn** of the glyphs — the text
of these columns is still painted across them, which is why the suite asserts
frames and column edges and no pixels — then `text-orientation: upright` and
`text-combine-upright`, wrapping's finer rules, an atomic inline box's own
inline size in a column, the selection's rects, and `vertical-align`.

**The turn is mended in Phase 1761**
([phase](../phases/1761-a-vertical-boxs-glyphs-are-turned.md),
[finding](../findings/1761-a-vertical-boxs-text-was-painted-across-its-column.md)):
the second of the four steps. A run of the mode now goes down the page on its
paint command — `runs_down` on `DrawTextCommand`, its `position.x` the column's
far side, the ascent edge — and `draw_text` emits each glyph's coverage mask read
at `(r, c)` where the upright run reads `(c, r)`, so a turned glyph is the
upright one transposed and nothing is re-rasterized: `l` is 7 by 13 upright and 13
by 7 turned, `abc` 26 by 13 and 13 by 26. `abc` in `vertical-rl` now paints from
`5,1` to `18,27`, inside the 20px column and along the 28.9 the browser's own
text rect (`1,0,19,28.91`) gives it. It also mended a mistake of the phase before:
the column pass took every fragment with a `box` for an atomic inline-level box,
and a text fragment has one — its `TextBox` — so its advance was never swapped
into its height and the paint began 28.9px into the 20px box. Still open:
`text-orientation: upright` and `text-combine-upright`, an atomic inline box's own
inline size in a column, the selection's rects, the inline painters of a fragment
(background, border, decoration), `vertical-align`, floats and bidi across
columns, and the `sideways-` and `tb` spellings.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, and the line
placement that sets `line.rect` and `frag.rect`), `include/litebird/layout/LayoutBox.hpp`
(`LineBox`, `InlineFragment`), `src/render/PaintCommand.cpp`
(`fragment_text_command`), `include/litebird/render/PaintCommand.hpp`
(`DrawTextCommand`), `src/render/FontRenderer.cpp` and
`src/render/BitmapRenderer.cpp` (the emitters at the `draw_text` call sites),
`tests/suites/`.

## Described in

CSS Writing Modes 3 §5.1 (the inline axis and the glyph orientation), §2.1 (the
`vertical-rl` and `vertical-lr` writing modes), §6.1 (`text-orientation`);
[the layout does not read `writing-mode`](990-the-layout-does-not-read-writing-mode.md),
whose first two phases are the block axis and a box's own sizes.

## Note

Measured on 29 December 2026 with `tools/watch/chrome.sh` (`/tmp/ifc`,
`/tmp/ifc2`) and this engine on the same scripts. The row was split from #990 by
a session that scoped it rather than started it: the inline formatting context is
1,600 lines of horizontal line building, and the painter has no orientation at
all — `DrawTextCommand` draws every run to the right from its position — so the
two move together or not at all.
