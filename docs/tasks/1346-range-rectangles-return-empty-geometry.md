# A non-empty `Range` has no client rectangles or bounding box

A task first filed after Phase 1325 misidentified six `Selection.modify` caret/line measurements as Range geometry. Inspection of `DomTraversalBindings.cpp` showed that `Range.getClientRects()` is a stub returning `[]`, and `getBoundingClientRect()` returns a new empty `DOMRect`; neither performs text measurement. This is separate from the `Selection.modify` caret-column fix in Phase 1346.

Phase 1387 implements both calls measured against Chromium 158.0.8127.0 across that whole list; the suite is `tests/suites/1387-range-client-rectangles.cpp` and the semantics it follows are [finding 1387](../findings/1387-the-rectangles-the-browser-hands-out-and-what-joins-them.md)'s.

**Still open:** none. The three places the two answers still part ways — an empty undecorated span's zero-width rect, a centered line's rect width off a unit-exact centering offset, and an inline picture's baseline-aligned y — are recorded in the finding; the last two are the inline layout's own answers, visible through an element's `getBoundingClientRect` the same way.

## Files

`src/js/DomTraversalBindings.cpp`, `tests/suites/`

## Described in

CSSOM View `Range.getClientRects()` and `Range.getBoundingClientRect()`; [Phase 1346](../phases/1346-selection-modify-uses-fragment-font-width.md) records the discovery.

## Note

Start with a non-collapsed range over one visible text fragment: compare every client rect and the bounding union with Chromium, then add wrapped and mixed-style fragments. Do not treat an empty result as a font-width disagreement.
