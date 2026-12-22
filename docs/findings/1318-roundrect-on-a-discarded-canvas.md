# Finding 1318: roundRect on a discarded canvas

## Wrong

A removed frame's retained HTML context kept recording through its saved own
`roundRect` closure. The closure also captured its context instead of
validating the receiver, and omitted ordered conversions, sequence/dictionary
radius reading, iterator behaviour and negative-radius errors.

## Change

[Phase 1318](../phases/1318-retained-canvas-roundrect.md) gives both context
prototypes a shared receiver-checked operation. It converts coordinates and
radii (scalar, dictionary in `wxyz` order, or a sequence read to `done`
without closing on failure), throws operation-realm `RangeError`s for bad
counts and finite negative radii after float narrowing, then checks HTML
receiver document loss. Offscreen lifetime remains independent. The engine's
retained inner-array `[x, y]` spelling differs from Chromium's dictionary
reading in three disclosed readings and is not claimed fixed.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1318.py --main MAIN_BINARY
--candidate build/litebird` reports 308 roundRect readings, 229 mended, 0 LOST
and the 3 disclosed nested-array differences; the original 17 and 269
coordinate controls remain exact. Seven native pixel controls are unchanged
against main, with 114 pre-existing Chromium differences on the new page. The
C++ suite is
`make -j2 suite SUITE=tests/suites/1318-retained-roundrect.cpp`.

## Open

Other retained path operations remain wrong on discarded HTML canvases, so the
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open. No general path or geometry repair is claimed.
