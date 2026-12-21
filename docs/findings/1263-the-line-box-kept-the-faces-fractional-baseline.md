# Finding 1263 — The line box kept the face's fractional baseline

- **Phase:** [1263 — A line box's baseline is a whole pixel below its top](../phases/1263-a-line-boxs-baseline-is-a-whole-pixel.md)
- **Task:** [A line box that holds an atomic inline is taller than Chromium's](../tasks/990-a-line-box-with-a-tall-atomic-inline-is-taller-than-chromiums.md)
- **Suite:** `tests/suites/1263-a-line-box-with-a-tall-atomic-inline-is-chromiums.cpp`
- **Date:** 2026-12-20

## Root cause

A line box's height is what sits above the baseline plus what sits below it.
The strut's share of that is the font's ascent and descent, and this engine
took both from the face as fractions of the em: at `16px` monospace, `15.5391`
above the baseline and `4.4609` below. Their sum is the line height, so a line
of text alone is right to the last digit — `20px` either way.

A box that stands *on* the baseline with nothing of its own below it exposes
the difference: a 20px inline-block is 20 above the baseline, and the line is
`20 + 4.4609` here against Chromium's `20 + 5`. The browser's face metrics are
whole pixels — Skia rounds an ascent down and a descent up — and half a pixel
of descent is a whole pixel of line box once the box is tall enough to be the
ascent.

The same fraction was in the painter, since layout and paint both ask
`FontRenderer::css_baseline_offset`; that is why the text of every line sat
half a pixel below where the browser draws it, and why fixing one caller and
not the other would have put the two out of step.

## What the fix is

The baseline is a whole pixel below the top of the line box. The face still
reports its fractional metrics, and the decoration lines are still placed from
them; what changed is one `std::floor` in the function both layout and paint
read.

## The rule this leaves

A measurement that agrees with the browser for the common case is not
evidence that the arithmetic is the browser's: `15.5391 + 4.4609` and
`15 + 5` are both `20`, and only a box that puts its own height above the
baseline tells them apart. The row was measured through such a box, which is
why it could name the two numbers the strut has in each engine.
