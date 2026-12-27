# A range's rectangle takes no unit snap, a `br` the range holds whole has no caret, a gap the line collapses away splits one node's run, and an inline under a covered inline of its own shows a box of its own

Filed from the landing trial of the Phase 1372 fold: `Range.getClientRects()` and `Range.getBoundingClientRect()` measure, but the behaviors Chromium 158.0.8127.0 answers differ on `main` `9176dc211` — a rect's edges are raw sums where the browser's are LayoutUnits (a left edge floors to 1/64 px, a right edge ceils, a zero-width one floors its x), a `br` a range holds whole answers nothing where the browser gives the caret just before it, that caret is the last rendered text before the br in document order (the br of `ab<b>cd</b><br>ef` ends the line the b's `cd` sits on, not the `ab` before it), a gap the line collapses away (the second space of `ab  cd`) splits one node's run where the browser answers one rect, and an inline under a covered inline of its own (`<b><i>xy</i></b>`) shows a box of its own where the browser answers the outer one's alone.

**Still open:** none. Phase 1387 mends all of them on the Phase 1372 machinery; the suite is `tests/suites/1387-range-client-rectangles.cpp` (twenty-three answers that are the browser's to the hundredth of a pixel, with Phase 1372's thirteen-case oracle byte-identical still) and [finding 1387](../findings/1387-four-rect-semantics-the-fold-found-and-mended.md) records each rule with its measurement.

## Files

`src/js/DomTraversalBindings.cpp`, `tests/suites/`

## Described in

CSSOM View `Range.getClientRects()` and `Range.getBoundingClientRect()`; [Phase 1372](../phases/1372-a-range-rect-is-measured-in-the-face-the-page-asked-for.md) carried the methods, [Phase 1387](../phases/1387-a-range-answers-its-client-rectangles.md) the mends.
