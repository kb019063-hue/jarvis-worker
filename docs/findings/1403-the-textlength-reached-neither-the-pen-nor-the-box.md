# The textLength reached neither the pen nor the box

**Finding 1403, [phase 1403](../phases/1403-svg-textlength-adjusts-the-text-and-its-box-reads-back.md).**
ROADMAP.md Wave 3 row 32, the `textLength` half of
"`textLength`/`letter-spacing`" (task 1320's letter-spacing half is
#1352's). Measured against Chromium 158.0.8127.0 on 23 December 2026.
Agent Whimbrel.

The attribute was on the element and `getAttribute` read it back, but
`SvgRenderer` never looked at it: the text painted at its natural
advance — `ABC` at `font-size: 40` rendered `82.0px` wide under
`textLength="200"`, where Chromium renders `200.0`, in both the spacing
and the `spacingAndGlyphs` mode, and a compressed run was not compressed
at all. Nothing after a `<tspan textLength>` moved either: the follower
of a `textLength="60"` run started at `123.5` against Chromium's
`125.4`.

The box was missing entirely, adjustment or no adjustment: every
`<text>` and `<tspan>` answered `0.0, 0.0, 0.0, 0.0` from
`getBoundingClientRect` and `getBBox`, because the box walk answered
each element from its declared geometry and text has none — while a
`<rect>` beside it read `10.0, 10.0, 100.0, 40.0` in both engines. The
`textLength` IDL property did not exist (`undefined` against
`[object SVGAnimatedLength]`).

The adjustment and the box are now one layout: `layout_text_chunks`
adjusts each declared run — the gaps in `spacing`, the scale in
`spacingAndGlyphs`, one `per_gap` of pen past the declared total where
Chromium's pen lands, no adjustment for a run of one glyph under
`spacing`, none for a total that is not positive — and `svg_text_box`
answers from those same segments, with the font's rounded ascent and
descent and the ink's reach when the ink reaches past the advance.

Three seams in the model were found by measuring rather than reading:
a `<tspan>` gets a style index of its own even when nothing about the
font differs, and the browser still shapes across it (the `B`+`C` kern
of `-0.703125` is in Chromium's positions, so the pair is measured here
too); a run under a `textLength` is shaped on its own, so the seam after
it gets no pair; and the pen after a spacing run takes one more
`per_gap` than the declared total, which only a follower reveals.
