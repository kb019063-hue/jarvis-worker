# `Selection.modify` measures line-movement caret columns at normal width

This task was first filed under a mistaken Range-geometry description after Phase 1325. The six relevant calls in `src/js/DomTraversalBindings.cpp` are in `sel_modify::Ctx::caret_x` and `line_points`: they measure the source caret column, preceding and current line pieces, fragment bounds, and per-boundary positions for `Selection.modify(..., "line")`. They omitted `font_width_class()`, so mixed-width fragments were measured at class 5 (normal).

Phase 1346 passes each fragment's font-width class through all six calls and adds a regression using the three patched Phase 1325 faces. The path of this file preserves the original task record; its former Range claim was incorrect.

**Still open:** none for this `Selection.modify` issue. `Range.getClientRects()` and `Range.getBoundingClientRect()` are stubs, not measurements; that distinct implementation work remains open in [task 1346](1346-range-rectangles-return-empty-geometry.md).

## Files

`src/js/DomTraversalBindings.cpp`, `tests/suites/1346-selection-modify-measures-the-fragment-width.cpp`

## Described in

[Phase 1325](../phases/1325-font-stretch-selects-a-face.md), [Phase 1346](../phases/1346-selection-modify-uses-fragment-font-width.md).

## Note

The Phase 1325 font's `X` advances 26/30/34px at 20px in width classes 3/5/7.
