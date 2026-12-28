# A font without `smcp` gets no small caps

Found by [Phase 1349](../phases/1349-font-variant-caps-asks-the-font-for-its-caps.md),
which made `font-variant-caps` ask the font for the six features CSS Fonts 4
§6.2 names. What it does not do is the fallback a browser supplies when the
answer is "this face has no such glyph".

## What is open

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
- ~~**Canvas `ctx.fontVariantCaps`** reaches the font's caps features for
  measurement and painting since [Phase 1392](../phases/1392-canvas-caps-reach-the-shaper.md).~~
  **Done in Phase 1506**
  ([phase](../phases/1506-canvas-synthesised-caps-paint-at-the-size-they-measure.md),
  [finding](../findings/1506-the-canvas-painted-the-capitals-at-the-wrong-size.md)):
  the synthesis Phase 1395 put in the shaper is the canvas's too — it shapes
  through the same `shape_text`, so a synthesised capital's *advance* was right
  as soon as it landed — and the canvas painter now draws it at that size, which
  `layout_text` was the one place in the tree not to do: `small-caps` `a` at
  20px is the 14×15 box from y 28 the browser draws, where it was 17×20 from
  y 24.
- ~~**`font-feature-settings`' raw tags.** `"smcp" 1` is a legal way to ask for
  the same feature and `parse_font_feature_ligatures` read only
  `liga`/`clig`.~~ **Done in Phase 1487**
  ([phase](../phases/1487-font-feature-settings-asks-the-font-for-its-caps.md),
  [finding](../findings/1487-the-low-level-door-asked-for-nothing.md)): the six
  tags have their own pair of bytes beside the ligature pair,
  `caps_flags()` composes them over the property the way §6.5 orders it (the
  low-level declaration last), and `abf` at 20px is 36px under `"smcp" 1`
  where it was 60. The tags this engine has no feature for (`kern`, `lnum`,
  `onum`, `zero`, `hist`, …) still parse and change nothing.
- **`font-variant`'s other components** — `historical-forms`, `lining-nums`,
  `oldstyle-nums`, `slashed-zero`, the east-asian and alternates groups — are
  accepted by the shorthand and dropped. They are the same kind of bit
  (`hist`, `lnum`, `onum`, `zero`, `fwid`, `hwid`, …) on the channel this phase
  extended.
