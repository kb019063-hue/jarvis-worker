# A font without `smcp` gets no small caps

Found by [Phase 1349](../phases/1349-font-variant-caps-asks-the-font-for-its-caps.md),
which made `font-variant-caps` ask the font for the six features CSS Fonts 4
§6.2 names. What it does not do is the fallback a browser supplies when the
answer is "this face has no such glyph".

## What is open

D
- ~~**Synthesis.** Chromium draws `font-variant-caps: small-caps` for a face with
  no `smcp` by substituting the uppercase glyphs and scaling them down; this
  engine draws the lowercase glyphs at full size, which is the same page with
  the declaration ignored.~~ **Done in Phase 1395**
  ([phase](../phases/1395-small-caps-a-font-does-not-have-are-synthesized.md),
  [finding](../findings/1395-the-caps-a-browser-draws-itself.md)): the uppercase
  glyph at `round(0.7 * size)` whole pixels, everything scaled under an `all-`
  value, the lowercase left alone under `unicase`, nothing under `titling-caps`,
  with `ShapedGlyph::synth_px` carrying the size to the rasterizer. Chromium 158
  reads 37.813 where this engine now reads 37.8.
  - **Still open from it:** a face with *some* of the six. The plan is per
    feature, but no fixture has `smcp` without `c2sc`, so what a browser does
    with the digits under `all-small-caps` on such a face is recorded as a guess
    and not graded.
- **Canvas `ctx.fontVariantCaps`** reaches the font's caps features for
  measurement and painting since [Phase 1392](../phases/1392-canvas-caps-reach-the-shaper.md).
  Synthesis for missing features remains open on Canvas as well as CSS text.
- **`font-feature-settings`' raw tags.** `"smcp" 1` is a legal way to ask for
  the same feature and `parse_font_feature_ligatures` still reads only
  `liga`/`clig`; §6.2's six tags reach the shaper through the property and not
  through the low-level declaration.
- **`font-variant`'s other components** — `historical-forms`, `lining-nums`,
  `oldstyle-nums`, `slashed-zero`, the east-asian and alternates groups — are
  accepted by the shorthand and dropped. They are the same kind of bit
  (`hist`, `lnum`, `onum`, `zero`, `fwid`, `hwid`, …) on the channel this phase
  extended.
