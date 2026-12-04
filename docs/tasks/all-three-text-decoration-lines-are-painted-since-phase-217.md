# All three `text-decoration` lines are painted since Phase 217

**All three `text-decoration` lines are painted since Phase 217** ([`docs/phases/217-three-lines-one-drawn.md`](docs/phases/217-three-lines-one-drawn.md), [finding 221](docs/findings/221-the-third-decoration-had-nowhere-to-go.md)): `line-through` and `overline` were parsed, carried on every `InlineFragment` and reported by `getComputedStyle`, and drawn by nothing — the inline painter asked only `has_underline()`, and finding 77 had recorded it as open since Phase 71. The two lines were skipped because their *y* had no honest source: the underline sat at `rect.height - 0.08em`, a fraction of the line box rather than of the face. `FontRenderer::decoration_lines` now rasterises `'x'` and `'H'` at the pixel size the painter will use and returns the face's x-height and cap height, so `line-through` runs through the x-height, `overline` at the cap height, and the underline half a descent under the baseline. Both text paths call the one helper, including the stand-alone text node that held no decoration at all.

**Phase 611** ([`docs/phases/611-text-decoration-style-colour-thickness.md`](docs/phases/611-text-decoration-style-colour-thickness.md), finding 611) reads `text-decoration-line`, `-style`, `-color` and `-thickness`, and the shorthand's full grammar, and paints each line in the style, colour and thickness the element computed.

**Phase 633** ([`docs/phases/633-text-decoration-inherit.md`](docs/phases/633-text-decoration-inherit.md), finding 633) takes `inherit` from the parent for the decoration longhands and the shorthand.

**Phase 663** ([`docs/phases/663-text-underline-position-offset.md`](docs/phases/663-text-underline-position-offset.md), finding 663) reads `text-underline-position` and `text-underline-offset`, inherits them, and paints the underline at their zero position and offset.

**Phase 681** ([`docs/phases/681-block-text-decoration-propagates-to-inline-descendants.md`](docs/phases/681-block-text-decoration-propagates-to-inline-descendants.md), finding 681) propagates a block's decoration through in-flow inline descendants and nested blocks while preserving the originating style. A descendant's `none`, `initial`, or `unset` does not cancel that line; floats, out-of-flow boxes, and atomic inline-blocks form propagation boundaries.

**Phase 683** ([`docs/phases/683-line-decoration-is-one-run.md`](docs/phases/683-line-decoration-is-one-run.md), finding 683) draws a line's decoration as one run across adjacent fragments and intervening spaces, instead of one rectangle per fragment. Runs split where the decoration changes, a fragment carries none, an atomic inline intervenes, or a fragment is invisible, so dash and wave patterns continue across fragments.

**Phase 729** ([phase](../phases/729-a-wavy-decoration-is-a-curve.md),
[finding](../findings/729-a-wave-drawn-as-columns-could-not-curve.md)) makes a
`wavy` line a curve: `wavy` is one `DrawWaveCommand` and
`BitmapRenderer::wave_centerline_distance` strokes the sine with coverage,
where it was a column of one-pixel rectangles quantised to whole pixels in
both axes — at the default thickness a half-pixel amplitude delivered as two
flat rows, and at 16px a single-ink-tone staircase. Rendered at 16px the ink
now has **53 tones** where it had **1**, with the same 16px travel; the display
list for one wavy line is **1 command** where it was **230**. Suite
`tests/suites/729-a-wavy-decoration-is-a-curve.cpp` fails on the reverted
painter. `make test` **760/760**, 114 cross-origin checks.

**Still open:** the wave's phase restarts at each decoration run (CSS does not
say, and browsers differ), `text-decoration-skip-ink` is absent, and propagated
block-origin decorations are still emitted per text fragment. Propagated block-origin decorations are emitted per text fragment; merging those origins into the line runs is outside Phase 681.

## Files

`src/render/PaintCommand.cpp`, `src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`, `src/css/StyleResolver.cpp`, `include/litebird/css/StyleResolver.hpp`, `src/css/CssParser.cpp`, `src/layout/LayoutBox.cpp`, `tests/test_suite.cpp`, `tests/suites/633-text-decoration-inherit.cpp`, `tests/suites/681-text-decoration-propagates-to-inline-descendants.cpp`, `tests/suites/683-line-decoration-is-one-run.cpp`

## Described in

[`docs/phases/217-three-lines-one-drawn.md`](docs/phases/217-three-lines-one-drawn.md), [`docs/findings/221-the-third-decoration-had-nowhere-to-go.md`](docs/findings/221-the-third-decoration-had-nowhere-to-go.md), CSS Text Decoration 3 §2, finding 77; [Phase 611](docs/phases/611-text-decoration-style-colour-thickness.md), [finding 611](docs/findings/611-the-decoration-longhands-were-dropped.md); [Phase 681](docs/phases/681-block-text-decoration-propagates-to-inline-descendants.md), [finding 681](docs/findings/681-block-decoration-did-not-reach-inline-text.md); [Phase 683](docs/phases/683-line-decoration-is-one-run.md), [finding 683](docs/findings/683-the-line-was-cut-at-every-fragment.md)

## Note

The Phase 217 suite counts decoration rectangles in the display list (three, not one) and checks each against its own box's baseline arithmetic and against `decoration_lines`; it fails at `lines.size() == 3` with the painter reverted.
