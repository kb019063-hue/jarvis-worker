# A `Range`'s rect is measured at the normal width

**A `Range`'s rect is measured at the normal width whatever `font-stretch` the
page asked for** — **closed by Phase 1372**
([phase](../phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md),
[finding](../findings/1372-the-range-asked-for-the-normal-face.md)).

`Range.getClientRects()` and `Range.getBoundingClientRect()` were stubs that
answered an empty array and a zero rectangle, so the wrong face had nothing to
show itself in. Phase 1372 gave them CSSOM View §4's geometry — a fragment per
line clipped to the range's offsets, the face's own box for the height, the
union without the end caret — and every `measure_text` call that belongs to a
text fragment's own style now passes `fs.font_width_class()`, the ones behind
`caret_x` and `line_points` included. `Selection.modify`'s line motion over a
two-face paragraph now lands where Chromium 158 puts it.


Phase 1325 carried `font-stretch` from the cascade through layout and paint, so
a run of text is measured and drawn in the face the page asked for. The text
metrics that `src/js/DomTraversalBindings.cpp` computes for
`Range.getClientRects()` and `Range.getBoundingClientRect()` were not part of
that pass: they call `FontRenderer::measure_text(text, size, weight, family,
italic, kerning)` — five arguments, so the width class defaults to `5`, the
normal one — and splice the pieces together with the same call for the
whitespace and the tails.

The result is a range whose quoted rectangle is the width of the normal face
while the line it sits on is the width of the condensed one. On a page whose
only styled text is a `<span>` with `font-stretch: condensed` inside a
`font-family` that has both faces, `range.getBoundingClientRect().width` is
wider than the fragment layout drew, and a selection highlight drawn from it
runs past the glyphs. `document.getSelection()` rectangles take the same path.

**Still open:** none of this. The canvas-shaped `measureText` for a hidden
element in `DomStyleBindings.cpp` takes a `font` string and is a separate
question — canvas has had its own `fontStretch` since Phase 902 and already
passes it.

## Files

`src/js/DomTraversalBindings.cpp` (`Range.getClientRects`, `Range.getBoundingClientRect`,
the fragment/whitespace measure calls), `tests/suites/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.cpp`,
`tests/computed/1372-range-rects.{html,js}`

## Described in

[`docs/phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md`](../phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md),
[`docs/findings/1372-the-range-asked-for-the-normal-face.md`](../findings/1372-the-range-asked-for-the-normal-face.md)

## Note

The oracle is a page whose `<span>` carries the condensed face and a range over
the same text: the range's rect and the fragment's rect are the same four
numbers in Chromium, and are not here. The three patched faces in
`tests/suites/1325-font-stretch-selects-the-face-the-page-asked-for.cpp` are a
ready fixture — the advances are 26/30/34 px per glyph at 20 px, so a 4-pixel
difference is not a rounding question.
