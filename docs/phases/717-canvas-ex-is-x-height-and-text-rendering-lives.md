# Phase 717 — an `ex` is the x-height, and `textRendering` is live

Finding 717. Row 56's two measurable items: `ex` was resolved as half an em
by both length parsers that take a font (the canvas spacing parser and the
filter-value parser), and `textRendering` was stored, round-tripped, and
read by nothing — the same attribute was measured whatever it said.

## The x-height, measured where the ink is

CSS's `ex` unit is the font's x-height. The engine already measures that
ink: `FontRenderer::decoration_lines` rasterises the face's `x` at the size
it will be drawn and reports where the coverage starts, which is what the
decoration painter places its wavy line by. Both parsers now go through it
instead of the `0.5em` guess:

- the spacing parser (`letterSpacing`/`wordSpacing`) takes the current
  `ctx.font`'s x-height — the setter parses against the current font, so
  `1ex` at 48px of this face is 27px, and at 96px it is 53;
- the filter parser takes the referencing element's font through
  `FilterEnvironment`, which gains the computed style's `font-family`,
  `font-weight` and `font-style` beside the `font-size` it already carried —
  `blur(1ex)` on a 48px `sans-serif` element is `blur(27px)`.

The x-height is integer-granular (it is measured off the rasterised glyph),
so the half-em reading is wrong exactly where that matters to a page: the
two coincide only where the face's lowercase happens to be half the point
size. No font-layer code changes: the measurement is the one public answer
the font layer already gives, asked from the canvas layer.

## `textRendering` decides kerning when `fontKerning` does not

`fontKerning` stays explicit and wins — `none` unkerns, `normal` kerns —
and an `auto` `fontKerning` now follows `textRendering`:
`optimizeSpeed` unkerns (CSS Text's text-rendering),
`optimizeLegibility` and `geometricPrecision` keep the kerning. "AV"
carries a kern pair, so the advance moves: 52.168 kerned, 54.7266 unkerned
at 40px, measurer and painter together (both run through `layout_text`,
which is where the flag is read — the painter's ink box reaches two pixels
farther when kerning is off). The ligature half of `optimizeSpeed` waits
for a shaper parameter: `shape_text` applies its GSUB ligatures
unconditionally, and gating them belongs to the font layer, which is under
another claim this week — the row keeps that piece.

## Verification

- **The suites**, `tests/suites/717-*.cpp` (new, three files, one `TEST`
  each, per the suite-per-file rule), assert **relative** values, the way
  Phase 417's suite does — the first cut pinned this sandbox's DejaVu
  numbers (27 at 48px, 53 at 96px, AV 52.168/54.7266) and CI's host font
  answered differently, which is exactly the trap the 417 suite's
  difference-shaped assertions were built to avoid: the spacing ex is
  asserted whole-pixel and unequal to the half-em reading (exact on every
  host: 24.0000 at 48px, 48.0000 at 96px) at two sizes and through both
  spacings; the filter ex is asserted as images against an x-height the
  suite itself measures with the spacing parser at the same font —
  `blur(1ex)` equalled to `blur(xh px)` and differed from the exact
  `blur(32px)` on an attached, styled canvas at 64px; and the four
  `textRendering` × `fontKerning` combinations are asserted as differences
  on the AV advance (`optimizeSpeed` = `fontKerning: "none"`, explicit wins
  both ways, legibility and precision keep the kerned advance) plus the
  drawn ink box reaching farther. Red check: checking the base
  `Canvas2D.cpp`/`Canvas2D.hpp` out over the fix and rebuilding, the filter
  suite fails at `xh !== 32` — pre-fix the measured "x-height" *is* half an
  em, which is the defect saying so itself.
- **Floors:** `make test` exits 0 — 732 engine suites and 114 cross-origin
  checks; js conformance 1153/1158, DOM 678/678, WPT 9570/9824, test262
  15416/15686 — all at or above their floors, unchanged.

## Remaining (row 56)

`fontStretch`/`fontVariantCaps` are stored and select no face; a ligature
takes one spacing, not one per character; `optimizeSpeed`'s ligature half
waits for a shaper parameter.
