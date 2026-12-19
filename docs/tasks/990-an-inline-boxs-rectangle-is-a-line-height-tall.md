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
the face's ascent and descent, each rounded to a whole pixel. `line-height` no
longer resizes it: `12px`, `30px` and `8px` lines all report `11px`, a padded
or bordered inline reports its edges outside that area (`17px`), and a span
holding a `12px` block reports `24px` in both engines.

**Still open:** where the content area *stands* in the leading. Chromium puts
it in the middle of the half-leading — a span in a `30px` line is at `y=21`,
this engine leaves it at the line's top, `12`. Doing it is four lines; it is
not done because the face is the host's and the place follows the face's
ascent, so the landed suites that pin an inline's `y` (1156's `b.top - w.top`
among them) read a different number on a host with another monospace — CI's
content area is `18` where this sandbox's is `19` at `font: 16px/20px
monospace` — and one that is not asserted is one that cannot regress. The row
that does it makes those suites measure the face first, as 1175 now does.

**Still open:** the rectangle of an inline on a line of two font sizes. With
`<span style="font: 20px/24px monospace">A</span><span>one</span>`, the small
span's rectangle begins at `39` where Chromium has `40`: the line's baseline is
the `20px` fragment's exact `18.92`, and the small span's top is that less its
own `9.28` ascent, `9.64`, floored to `9`. Chromium's is a whole-pixel
baseline. Rounding that is the inline formatting context's (Phase 1212 leaves
it as it finds it), and it is a row of its own rather than a corner of this
one.

The strike of this row waits for room: its four words and two links are 175
bytes, and `AGENTS.md` on the merge with `main` would weigh 80,192 of the
80,000 it may, so the row stays open, as row 161's does.

A corpus page cannot grade an inline element at all: `--dump-layout` prints an
`InlineBox` as `w=0 h=0`, so `make reference-diff` compares nothing with
Chromium's `18.0625 by 11`. The page was written, `7 of 15 boxes` read wrong,
and it was taken out; the numbers are pinned by relations in suite 1212 and by
the probe of the phase file.

`Range.getClientRects()` still answers an empty list where Chromium answers
the text's rects — a row of its own.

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
