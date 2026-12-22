# A `Range`'s rect is measured at the normal width

**A `Range`'s rect is measured at the normal width whatever `font-stretch` the
page asked for** (found by Phase 1325, [phase](../phases/1325-font-stretch-selects-a-face.md),
[finding](../findings/1325-the-computed-value-nobody-asked-the-font-for.md)).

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

**Still open:** every `measure_text` call in `DomTraversalBindings.cpp` that
belongs to a text fragment's own style (the ones at lines ~2086, ~2100, ~2104,
~2223, ~2243, ~2246 on the tree of Phase 1325) should pass
`fs.font_width_class()`, as layout's did; the whitespace-only pieces should use
the same class as the fragment they belong to. `DomStyleBindings.cpp`'s
`measureText` for a hidden element (~13749) takes a canvas-shaped `font` string
and is a separate question — canvas has its own `fontStretch` since Phase 902
and already passes it. Nothing about the layout cascade is open here; only the
`Selection`-side consumer.

## Files

`src/js/DomTraversalBindings.cpp` (`Range.getClientRects`, `Range.getBoundingClientRect`,
the fragment/whitespace measure calls), `tests/suites/` (one new suite, which
must fail on the tree of Phase 1325)

## Described in

Nothing yet: this file is the description, filed by Phase 1325.

## Note

The oracle is a page whose `<span>` carries the condensed face and a range over
the same text: the range's rect and the fragment's rect are the same four
numbers in Chromium, and are not here. The three patched faces in
`tests/suites/1325-font-stretch-selects-the-face-the-page-asked-for.cpp` are a
ready fixture — the advances are 26/30/34 px per glyph at 20 px, so a 4-pixel
difference is not a rounding question.
