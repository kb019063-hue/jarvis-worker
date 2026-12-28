# Phase 1506: a canvas paints a synthesised capital at the size it measured

Roadmap: Tier 1 row 1's `font-variant-caps` clause, the Canvas side, via
[the caps task](../tasks/1349-small-caps-a-font-does-not-have.md)'s Canvas
bullet. Finding:
[1506](../findings/1506-the-canvas-painted-the-capitals-at-the-wrong-size.md).
Phase 1392 taught the canvas to ask its face for the caps features; Phase 1395
taught the shaper to synthesise them for a face that has none, and `synth_px`
carries the size each synthesised glyph is drawn at.

## What was wrong

One call in `CanvasRenderingContext2D::layout_text`:

```c++
const GlyphBitmap& g =
    FontRenderer::instance().get_glyph_shaped(shaped[si], px_size, parsed.weight);
```

`px_size` is the run's size. A synthesised small capital is not drawn at the
run's size — Phase 1395 shapes it as the uppercase glyph at
`round(0.7 * font-size)` whole pixels, and `ShapedGlyph::synth_px` says which —
and the DOM painter reads it (`FontRenderer::draw_text_run`,
`shaped[i].synth_px > 0 ? shaped[i].synth_px : px_size`). The canvas measured
with the small advance and rasterised the full-size glyph over it. Its coverage
buffer is cut at the advance (`ceil(max_x) + pad + 2`), so the ink came out
clipped rather than merely large, which is why it read as a taller capital in
the wrong place rather than an obviously oversized one.

Chromium 158.0.0, read through `tools/watch/chrome.sh` on 27 December 2026 with
the page and script this phase's suite repeats in C++ — `tests/font/1395-nocaps.ttf`
(`a` 400, `A` 1000 per 1000 em, no `GSUB` at all), 20px, `fillText` at (10, 40)
on a 120×60 canvas:

| case | `measureText().width` | ink w×h | ascent | descent | left | top |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| Chromium, `normal` `a` | 8 | 20×20 | 16 | 4 | 10 | 24 |
| Chromium, `small-caps` `a` | 14 | **14×15** | **12** | **3** | 10 | **28** |
| Litebird before, `small-caps` `a` | 14 | **17×20** | **16** | **4** | 10 | **24** |
| Litebird after, `small-caps` `a` | 14 | 14×15 | 12 | 3 | 10 | 28 |
| Chromium, `14px` `A`, which is what the second row claims to be | 14 | 14×15 | 12 | 3 | 10 | 28 |

The page is the fixture embedded as two `@font-face` data URIs, a `div` in each
family laid out with `getBoundingClientRect()` before the first measurement, and
a canvas per case; the script prints `measureText`'s width and ink box beside
each other. The forced layout is not decoration: a canvas that names a family no
element has laid out yet gets the host's fallback face, in both engines, and
then the two engines agree with each other and neither has measured the fixture
— which is how the first version of this probe came to "agree" about a font it
was not drawing.

The advance was right before and after — 14, not 8 — so this was never a
measurement bug: `measureText` answered the right width and the wrong ink, and
`actualBoundingBoxAscent` was 16 where the browser says 12. The painter now
draws the glyph at the size the measurement used, which is the one line the DOM
painter has had since Phase 1395.

## What changed

- `src/render/Canvas2D.cpp` — `layout_text`'s rasteriser asks for
  `shaped[si].synth_px` when it is set, and the run's `px_size` otherwise, the
  same choice `FontRenderer::draw_text_run` makes:
  `const int glyph_px = shaped[si].synth_px > 0 ? shaped[si].synth_px : px_size;`.
  One call site serves `fillText`, `strokeText` and `measureText`'s ink metrics,
  because all three walk this layout; `OffscreenCanvas` goes through the same
  context.

Nothing else moved: the shaper already set `synth_px` (Phase 1395), the caps
bits already reached it from `ctx.fontVariantCaps` (Phase 1392), and the ink
bookkeeping (`ink_left`/`ink_right`/`ink_ascent`/`ink_descent`, which is what
`measureText` answers) is computed from the same `GlyphBitmap`, so it now
describes the glyph that is drawn rather than the one that was not.

## What it was measured with

- `tests/suites/1506-canvas-synthesised-caps-paint-at-the-size-they-measure.cpp`,
  124 checks, repeating the browser page in C++ on both a canvas and an
  `OffscreenCanvas`, in three sections: the advances (8 / 14 / 14) so the ink is
  graded against the measurement it belongs to; the ink box of a synthesised
  capital in all six numbers of the table above, **equal to the box
  `14px NoCaps1395` draws for `A`**, with `all-small-caps` on both a lowercase
  and a capital giving the same box, a capital under `small-caps` keeping the
  full-size box (`M`, 20×20 from 24), a two-glyph run (`ab`, 28 wide in the
  browser and 29 here), a mixed run (`aB` as tall as its capital) and the
  stroked outline (16 tall from 28); and, third, `tests/font/1349-caps.ttf`,
  whose `smcp` really exists — 12px advance, full-size vertical box, unchanged.
  The suite fails on main's code at its 16th check (`ink.width` 17, and the
  ascent, height and top behind it) and passes on this one.
- `make test`: **1297 of 1297 suites pass**, this one among them, with the font
  registry put back as it was found.
- `make diff-computed`, `make render-conformance` (`toDataURL` 45,016/45,016)
  and the document checks are unchanged: no computed value and no page in the
  pixel corpus paints a synthesised capital through a canvas.

## What is still open

- **The ink buffer is cut at the advance.** In the same probe the `normal` rows
  disagree for a reason of their own: `20px NoCaps1395` draws `a` as an em-wide
  box (Chromium's ink 20 wide, ascent 16) over an 8px advance, and this engine
  cuts the coverage buffer at `ceil(max_x) + pad + 2` = 11, so a glyph that
  overhangs its advance is clipped. It is visible in the table's first row and
  was there before this phase; it is not a caps question — any overhanging
  glyph, an italic or a swash would show it — and it wants a row of its own
  rather than a second change here.
- **A face with some of the six caps features** is still Phase 1395's open
  question, unchanged.
- **The `font-variant` non-caps components** are still open on the task,
  unchanged.
