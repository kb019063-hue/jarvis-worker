# Finding 1251: retained path operations

## Wrong

A frame's retained HTML 2D context recorded a path through its old `rect`
closure after document disposal. `bezierCurveTo` had the same captured-owner
behavior and was necessary to prevent a loss in the existing lifecycle control.

## Change

[Phase 1251](../phases/1251-retained-rect-and-bezier.md) makes both shared,
receiver-checked numeric operations use the receiver's existing document-loss
state, after all argument conversions; offscreen drawing remains independent.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1251.py --main MAIN_BINARY
--candidate build/litebird` reports 58/75 rect and 40/57 bezier readings mended,
zero LOST on both, the original 17 and 269 coordinate controls exact, and zero
changed pixels in both native pixel controls. The new native pixel page retains
196 pre-existing Chromium differences. The C++ suite is
`make -j2 suite SUITE=tests/suites/1251-retained-rect.cpp`.

## Open

Saved `arc` and `quadraticCurveTo` still record on a discarded HTML canvas;
Chromium does not. The [task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open, and the phase does not claim other path operations repaired.
