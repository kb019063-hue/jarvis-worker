# A font without `smcp` gets no small caps

Found by [Phase 1349](../phases/1349-font-variant-caps-asks-the-font-for-its-caps.md),
which made `font-variant-caps` ask the font for the six features CSS Fonts 4
§6.2 names. What it does not do is the fallback a browser supplies when the
answer is "this face has no such glyph".

## What is open

- **Synthesis.** Chromium draws `font-variant-caps: small-caps` for a face with
  no `smcp` by substituting the uppercase glyphs and scaling them down (and
  `petite-caps` by a smaller factor again); this engine draws the lowercase
  glyphs at full size, which is the same page with the declaration ignored.
  Getting it right needs a per-glyph scale and advance in the shaped run --
  `PositionedGlyph` carries advances and offsets and no size -- and a rasterizer
  call at that size, so it is a change to the shaper's output contract, not a
  flag.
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
