# The rest of the two word separations: SVG `<text>`, the terminal grid, ligature suppression

Found by Phase 1320 ([phase](../phases/1320-letter-spacing-and-word-spacing-reach-the-line.md),
[finding](../findings/1320-the-two-word-separations-were-never-read.md)) while
making `letter-spacing` and `word-spacing` reach the width layout measures and
the pen the painter moves. CSS text is done; these three are not, and the table
had no room for a row of its own.

## SVG `<text>` does not read either property

**Done in Phase 1352** ([phase](../phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md),
[finding](../findings/1352-svg-text-read-neither-word-separation.md)): both
properties join the SVG style grammar (presentation attribute and `style`
attribute), the ink is spaced, and the advance, a `text-anchor` and a following
`<tspan>` follow the CSS rule rather than the Canvas one. What the phase found on
the way, and fixed: `apply_text_spacing` put a character's gap after the
character itself, so a pair of letters painted with no gap. A `<style>` rule for
either property still reaches no SVG element — that is
[its own task](1352-svg-presentation-properties-do-not-see-the-cascade.md).
The measurement above is kept as the record of what was wrong.

Measured 21 December 2026 on the phase's branch, from the engine's own PNG
path: `<text style="font-size:40px">AB</text>` paints ink 50px wide (columns
1–51), and with `letter-spacing: 40px` added, the same 50px. Chromium moves the
second glyph.

`src/render/SvgRenderer.cpp` shapes and measures through a Canvas 2D context
(`ctx.measure_text(...)`), whose `letterSpacing`/`wordSpacing` are the *Canvas*
attributes of Phase 417 and not the element's computed style. The fix is to
hand that context the fragment's computed `letter_spacing_px`/`word_spacing_px`
the way `DrawTextCommand` is handed them, and to decide, once, whether SVG text
follows the CSS rule (a space after every character, the last included) or the
Canvas one (between characters) — the SVG 2 `text` layout model follows CSS,
`x`-positioned `<tspan>`s and `textLength` being text layout and not canvas
drawing.

An older gap of the same element, met while measuring this one: an SVG
`<text>`'s `getBoundingClientRect()` answers 0 and `Range.getClientRects()`
answers nothing at all. That is not this row's to fix and is written here only
so the next reader knows the doors are shut rather than wrong.

## The terminal renderer keeps its grid

`src/render/TerminalRenderer.cpp` puts one character in one cell, so the
spacing of the characters before it cannot move it. That is the renderer's
nature rather than a defect — the bitmap and web renderers both follow the pen
— but a page whose layout says a run is 30px wider than its ink draws in a
terminal at the unspaced columns. Whether the terminal should widen a cell, or
drop the glyphs that no longer fit, is a decision nobody has made.

## Ligature suppression is not measured

CSS Text 3 §3.1: a non-zero letter spacing disables common ligatures. This
phase did not read what Chromium 158 does with `fi` at `letter-spacing: 1px`,
so nothing was changed on that account and the shaper keeps the flags the
element's `font-variant-ligatures` and `font-feature-settings` set. The width
of `fi` would not tell the two apart — the ligature's advance is close to the
two glyphs' — so the oracle here is the ink of a rendered pair, as Phase 1035
read it for `font-variant-ligatures: none`.

## Files

`src/render/TerminalRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`
(`apply_char_spacing`, which is where the ligature decision would be made),
`src/render/FontRenderer.cpp` (the two still-open halves: the terminal grid and
the ligature flags)
