# An inline generated box takes no padding, border or margin: it is laid out as its text alone

**Work in progress in Phase 1172** ([phase](../phases/1172-inline-generated-boxes-take-inline-edges.md), [finding](../findings/1172-an-inline-pseudo-was-only-a-text-run.md)): an inline `::before` or `::after` in an ordinary block or inline-block host is represented as an `InlineNode` with an optional text child, rather than a bare text run. Padding, border, and inline advance are fixed. After the landing watch reported an empty generated inline with `margin: 0 5px` between text as 0px rather than 10px, a local Chromium 158 reproduction found the empty inline owner's `getBoundingClientRect()` omitted the margin-only generated fragments (0px vs 10px); the geometry synchronizer now includes those positive fragments. The focused case passes locally; the landing watch must remeasure before the report is cleared. The flex/grid blockification path is unchanged.

The focused suite checks Chromium 158's widths in 16px/20px monospace: 58.17px for text with 4px padding and a 1px border, 48.53px for empty content with those edges, 58.53px with an additional 5px horizontal margin, and 48.53px for a real empty `<span>` control. The baseline returned 48.16px, 38.53px and 38.53px for the generated cases. The focused suite and the generated-box flow, background-picture and empty positioned/floated-box suites pass.

**Still open:** nothing in the horizontal edge cases measured here. Inline generated boxes in flex/grid containers remain on their existing blockification path.

## Files

`src/layout/LayoutTree.cpp`, `tests/suites/1172-an-inline-generated-box-takes-its-edges.cpp`

## Described in

CSS 2.1 §9.2.2 and §10.3.1; CSS Pseudo-Elements 4 §4.1; [Phase 1172](../phases/1172-inline-generated-boxes-take-inline-edges.md).

## Note

`make suite SUITE=tests/suites/1172-an-inline-generated-box-takes-its-edges.cpp` runs the regression suite.
