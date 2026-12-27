# Finding 1346: `Selection.modify` used normal width for caret columns

**Date:** 2026-12-11
**Phase:** [`1346`](../phases/1346-selection-modify-uses-fragment-font-width.md)

`Selection.modify('move', 'forward', 'line')` maps a caret's horizontal column from one line to another. Phase 1325 taught layout and paint to honor CSS `font-stretch`, but the separate geometry in `DomTraversalBindings.cpp` still asked `FontRenderer::measure_text` for its default width class, 5. With mixed-width inline fragments, that made the measured source column, target fragment bounds or caret boundary disagree with the advances used by layout.

The six calls are in `sel_modify::Ctx::caret_x` and `line_points`: the visual-fragment caret, the logical-piece prefix and preceding-piece sum, the target fragment width, and its RTL-tail or LTR-prefix boundary positions. Phase 1346 passes each fragment's `font_width_class()` at all six sites. A fragment without a computed style keeps the existing normal-width fallback.

## What exposed it

The host fonts are all width class 5, so the regression patches three faces from `tests/font/661-first.ttf` with `OS/2.usWidthClass` 3, 5 and 7 and glyph advances of 1300, 1500 and 1700 units. At 20 px, two `X`s measure 52, 60 and 68 px. The page registers the faces as condensed, normal and expanded and uses mixed-style inline fragments on three lines.

The regression passes through three different geometry paths: the source line has an expanded fragment before a condensed caret; a target line has two adjacent condensed fragments; and a smaller normal-width source maps into that mixed condensed target. On Chromium 158.0.0 the cases return `true:5`, `true:4` and `true:1`. The pre-fix `main` returns `true:6`, `true:3` and `false:2`; the fixed build agrees with the browser on all three, **mending 3 lines with LOST 0**. The standalone suite also passes all 33 checks.

## What this does not claim

- It does not implement or claim Range rectangles. `Range.getClientRects()` is a stub returning `[]`, and `Range.getBoundingClientRect()` returns an empty `DOMRect`; neither method measures text. That separate work remains open in [task 1346](../tasks/1346-range-rectangles-return-empty-geometry.md).
- It does not change font selection, rendering, or variable-font instancing. It supplies the already-computed fragment width class to the caret/line geometry that had omitted it.
