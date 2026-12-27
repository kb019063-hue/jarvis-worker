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

## Ligature suppression

**Done in Phase 1465**
([phase](../phases/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.md),
[finding](../findings/1465-the-ligature-outlived-the-spacing.md)): CSS Text 3
§3.1 turns the optional ligatures off when the effective spacing between two
characters is not zero. `ComputedStyle::ligature_flags()` now clears common,
contextual, discretionary and historical when `letter-spacing_px` is not `0`,
and leaves required ligatures (`rlig`) alone. Chromium 158.0.0 measured `fi` at
100px as 63 unspaced and **83** at `letter-spacing: 10px`; the engine answered
62.99 and **72.99**, the ligature taking one of the two spaces. It answers
82.99 now, the hundredth being the face's own advance.

The width did tell the two apart after all, because the two characters are
spaced and the one ligature glyph was not.

~~Canvas 2D's own `letterSpacing` keeps its ligature and counts `n - 1` spaces
where Chromium counts `n` (`fi` stays at 62.99 whatever `ctx.letterSpacing`
says; `abc` is `+20` against the browser's `+30`).~~ **Done in Phase 1483**
([phase](../phases/1483-canvas-letter-spacing-counts-every-character.md),
[finding](../findings/1483-the-canvas-counted-one-space-too-few.md)): the
canvas spaces every character, the last one's gap in the advance alone, adds
the word space to every `U+0020` unless the string opens with one, and shapes
with `kLigNone` at a non-zero letter spacing, so `fi` is two glyphs 20px wider
than the ligature — 70 of 70 Chromium readings within 0.02px.

**Still open:** justification is the standard's other door into the same rule.

## Files

`src/render/TerminalRenderer.cpp` (the terminal grid),
`include/litebird/css/StyleResolver.hpp` (`ComputedStyle::ligature_flags`, the
ligature decision since Phase 1465)
