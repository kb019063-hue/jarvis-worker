# An inline box's rectangle is as tall as its line-height, where Chromium 158 gives the font's own height

`<span>one</span>` in a line of `font: 10px/12px monospace` had a
`getBoundingClientRect().height` of `12px` in the engine and `11px` in
Chromium 158.0.8127.0; with `line-height: 30px` on the span, `30px` against
`11px`. An inline element's rectangle was the union of its line-box fragments,
and a fragment was as tall as the line. Measured on 9 December 2026 on the
merge base `a7a3bcee`.

With a block-level box inside the inline — a `<div>` in the span, or the
block-level generated box of Phase 990 — the inline's rectangle was `24px`
here and `23px` in Chromium: the block's `12px` and one line of the inline,
which Chromium measures at the font's own height.

**Done in Phase 1212**
(`docs/phases/1212-an-inline-boxs-rectangle-is-the-fonts-own-height.md`,
finding 1212): the fragment an inline element reports is its content area —
the face's ascent and descent, each rounded to a whole pixel — placed where
the leading leaves it and floored to a whole pixel, which is where Chromium's
inline rectangles stand. `line-height` now moves the box and does not resize
it: `12px`, `30px` and `8px` lines all report `11px`, a padded or bordered
inline reports its edges outside that area (`17px`), and a span holding a
`12px` block reports `24px` in both engines.

**Still open, as rows of their own:** on a line of two font sizes the smaller
span's top is `39` where Chromium has `40` — the engine's line baseline for a
`20px` fragment in a `24px` line is fractional, and rounding it is the inline
formatting context's business. `Range.getClientRects()` still answers an
empty list where Chromium answers the text's rects. And a corpus page cannot
grade an inline element at all: `--dump-layout` prints an `InlineBox` as
`w=0 h=0`, so `make reference-diff` would compare nothing with Chromium's
`18.06 by 11` — the phase measured with a probe and pinned relations in suite
1212 instead.

## Files

`src/layout/LayoutTree.cpp` (the union of line-box fragments for an inline
element), `tests/suites/1212-an-inline-boxs-rectangle-is-the-fonts-own-height.cpp`

## Described in

CSSOM View §6 (`getBoundingClientRect` is the union of the border boxes);
CSS 2.1 §10.8.1 (the inline box and the line box — the content area and the
half-leading above and below it); Chromium 158.0.8127.0, measured on 9
December 2026 and again in Phase 1212;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the inline element that holds a block-level generated box; wrong
on every inline element. Chromium's rectangle is the font's, and its whole
pixels vertically are its own rounding: every `y` and `height` it answers for
an inline is whole, and every `x` and `width` is not.
