# Finding 1506: the canvas painted the capitals at the wrong size

Phase: [1506](../phases/1506-canvas-synthesised-caps-paint-at-the-size-they-measure.md).

## The finding

A synthesised small capital has two sizes in it. The *advance* is the uppercase
glyph's at `round(0.7 * font-size)` whole pixels — Phase 1395's rule, applied in
the shaper and carried per glyph in `ShapedGlyph::synth_px` — and the *glyph*
is that same uppercase glyph at that same size. `FontRenderer::draw_text_run`
reads both, because Phase 1395 made the element's painter read `synth_px`. The
canvas read only the first. `CanvasRenderingContext2D::layout_text` measured the
shaped run, then asked `get_glyph_shaped` for every glyph at the run's
`px_size`, so a face with no `smcp` got a capital drawn a third larger than the
space measured for it.

What made it hard to see is that the wrong answer was not simply big. The canvas
allocates its coverage buffer from the advance it measured
(`ceil(max_x) + pad + 2`), so the full-size glyph was painted *clipped*: `a`
under `small-caps` at 20px came out 17×20 with its ascent 16 and its top at 24,
where Chromium 158 draws 14×15 from 28. A reader comparing two screenshots sees
a capital slightly too large and four pixels too high, not a capital at 1.4
times the size; a reader comparing numbers sees the ascent and the top disagree
with the width, which is the shape of the bug.

That is also why the phases that came before it did not catch it. Phase 1392
graded `measureText` widths and whether the ink existed at all (`r1 < r0`), both
of which are right when only the advance is wrong. Phase 1395 graded the shaped
run's glyph ids, advances and `synth_px`, and the element's painted ink — a
canvas was not in its fixture. The canvas suite has asserted the synthesised
advance since Phase 1395's rule reached it, and an advance is exactly what this
bug keeps correct.

## What it is not

- It is not a measurement bug. `measureText().width` was 14 for `small-caps`
  `a` before this change and is 14 after it. What was wrong in `measureText`
  was its ink half, `actualBoundingBoxAscent`/`Descent`, which come from the
  same glyph bitmap the painter uses: 16/4 where the browser says 12/3.
- It is not about the faces that have the feature. `tests/font/1349-caps.ttf`
  substitutes real `smcp` glyphs, `synth_px` is zero, and its ink is the
  full-size box before and after — the suite checks that it did not move.
- It is not about the DOM. The element painter has read `synth_px` since Phase
  1395; this phase made the canvas do what it already did.
- It is not the canvas's overhanging-glyph clipping, which shows in the same
  probe's `normal` rows (a glyph whose box is its em against an 8px advance:
  20 columns in Chromium, 11 here) and is a separate defect, older than this
  phase and not a caps question.

## The number that made it visible

`tests/font/1395-nocaps.ttf` at 20px draws `a` as `A` at 14px, which is a
14×15 box whose top is 12px above the baseline. The canvas drew it 17×20 with
its top 16px above the baseline — the full-size capital, cut off at the advance
it had measured 0.7 of. Four numbers, one line of a script, and the advance
that was right sitting next to the ascent that was not.
