# A non-empty `Range` has no client rectangles or bounding box

A task first filed after Phase 1325 misidentified six `Selection.modify` caret/line measurements as Range geometry. Inspection of `DomTraversalBindings.cpp` showed that `Range.getClientRects()` is a stub returning `[]`, and `getBoundingClientRect()` returns a new empty `DOMRect`; neither performs text measurement. This is separate from the `Selection.modify` caret-column fix in Phase 1346.

**Still open:** implement visible text-range rectangles and their bounding union, measured against Chromium for single and mixed inline fragments, line wrapping, whitespace, and collapsed/empty ranges.

## Files

`src/js/DomTraversalBindings.cpp`, `tests/suites/`

## Described in

CSSOM View `Range.getClientRects()` and `Range.getBoundingClientRect()`; [Phase 1346](../phases/1346-selection-modify-uses-fragment-font-width.md) records the discovery.

## Note

Start with a non-collapsed range over one visible text fragment: compare every client rect and the bounding union with Chromium, then add wrapped and mixed-style fragments. Do not treat an empty result as a font-width disagreement.
