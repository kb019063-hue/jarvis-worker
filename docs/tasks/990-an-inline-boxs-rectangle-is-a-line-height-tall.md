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

**Phase 1253**
([phase](../phases/1253-an-inline-boxs-content-area-stands-in-its-half-leading.md),
[finding](../findings/1253-the-content-area-stood-at-the-top-of-its-line.md))
puts the content area where Chromium puts it: half of `line-height - content`
below the top of its line, floored, so a span in a `30px` line stands `5` down,
in a `20px` line at its top and in a `12px` line `4` above it — Chromium 158's
three answers. `src/layout/LayoutTree.cpp`, two lines, and the four landed
suites that pinned an inline's `y` now measure the face first (`1156`, `1175`,
`1195`, `1196`), so CI's monospace — an `18px` content area in a `20px` line
where this sandbox has `19` — moves them and they still pass.

**Still open:** a line box shorter than its strut. `line-height: 8px` at
`font: 16px` is `9.54px` tall here and `8px` in Chromium, because the line's
height is taken from the strut's ascent and descent rather than from its
`line-height`, so the span in it stands at `-5` where the browser has `-6`.
That is the line box's own arithmetic (`finish_line`), not the rectangle's, and
it is a row of its own — **done in Phase 1402**
([phase](../phases/1402-a-line-box-is-as-tall-as-its-struts-line-height.md),
[finding](../findings/1402-the-line-took-its-height-from-the-baseline.md),
[row](../tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md)): a
fragment's baseline no longer grows the line past the fragment's own height, so
`font: 16px/8px` is an 8px line and `line-height: 0` a zero-tall one, as
Chromium 158 answers, and the span in a short line stands where the browser puts
it.

**Done in Phase 1422** ([phase](../phases/1422-a-smaller-font-in-a-short-line.md),
[finding](../findings/1422-the-short-line-lost-the-fragments-extent.md)): the
rectangle of an inline on a line of two font sizes now uses the rounded face
baseline and the inline box's own half-leading. The saved 140-case mixed-font
probe and the 3-case two-sibling-font probe agree with Chromium on line height,
span top, and span content height; the earlier `39`/`40` measurement is no
longer open.

The strike of this row waited for room: its four words and two links are 175
bytes, and `AGENTS.md` on the merge with `main` weighed 80,192 of the 80,000 it
may. It is struck through since 28 December 2026 (#1562), the file having 3,381
bytes of room again.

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

**Struck in the table.** Nothing is left: Phases 1212, 1253 and 1422 closed the
rectangle, the half-leading that places it and the mixed-font line, and the
short-line clause this file carried is Phase 1402's row.
