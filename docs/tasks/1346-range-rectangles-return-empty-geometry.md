# A non-empty `Range` has no client rectangles or bounding box

**Closed by Phase 1372**
([phase](../phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md),
[finding](../findings/1372-the-range-asked-for-the-normal-face.md)).
`Range.getClientRects()` now lists CSSOM View §4's rectangles — one per text
fragment per line, clipped to the range's own offsets, an element the range
holds whole as its border box, a collapsed range as the one zero-wide caret
rect — and `Range.getBoundingClientRect()` is their union, without the zero-wide
rect a range's end earns when it covers no text. Both are measured in the face
the page asked for. Thirteen cases of `tests/computed/1372-range-rects` are
byte-identical to Chromium 158.

A task first filed after Phase 1325 misidentified six `Selection.modify` caret/line measurements as Range geometry. Inspection of `DomTraversalBindings.cpp` showed that `Range.getClientRects()` is a stub returning `[]`, and `getBoundingClientRect()` returns a new empty `DOMRect`; neither performs text measurement. This is separate from the `Selection.modify` caret-column fix in Phase 1346.

**Still open:** none of the geometry. Chromium emits a separate rect where two
fragments of one text node meet on one line and this engine merges them; a
`zoom` and a scroll on the same ancestor are composed in one place
(`scroll_offsets_of`) and rounded per rect.

## Files

`src/js/DomTraversalBindings.cpp`,
`tests/suites/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.cpp`,
`tests/computed/1372-range-rects.{html,js}`

## Described in

CSSOM View `Range.getClientRects()` and `Range.getBoundingClientRect()`;
[Phase 1346](../phases/1346-selection-modify-uses-fragment-font-width.md) records
the discovery,
[Phase 1372](../phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md) the
implementation.

## Note

Start with a non-collapsed range over one visible text fragment: compare every client rect and the bounding union with Chromium, then add wrapped and mixed-style fragments. Do not treat an empty result as a font-width disagreement.
