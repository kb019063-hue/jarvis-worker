# Finding 1392: Canvas caps never reached the font

`ctx.fontVariantCaps` accepted and retained its values, but Canvas text called
`FontRenderer::shape_text` without the caps feature flags. A face with real
`smcp` glyphs therefore measured and painted exactly as `normal` instead of
using them. The bug affected HTML Canvas and OffscreenCanvas in both
measurement and painting. Phase 1392 passes the selected feature bits in every
Canvas shaping path; synthesis for missing features is still open.

With the fixture in `tests/font/1349-caps.ttf`, `abfAB` at 20px measured 100px
in the old Canvas for both `normal` and `small-caps`, versus Chromium 158's
100px and 76px. Reproduce the full 120-reading trial with
`TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1392-canvas-caps` after
placing a baseline binary at `/tmp/watch/pm/litebird`: 28 mended, none lost,
and six mixed-script fallback differences remain. The focused suite reports
37 checks; see [phase 1392](../phases/1392-canvas-caps-reach-the-shaper.md).
