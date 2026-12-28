# Finding 1300: ellipse on a discarded canvas

## Wrong

A removed frame's retained HTML context kept recording through its saved own
`ellipse` closure. The closure also captured its context instead of validating
the receiver, and omitted ordered conversions and negative-radius errors.

## Change

[Phase 1300](../phases/1300-retained-canvas-ellipse.md) gives both context
prototypes a shared receiver-checked operation. It validates narrowed numeric
values, throws a realm-correct DOMException for negative major or minor radii,
then checks HTML receiver document loss. Offscreen lifetime remains independent.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1300.py --main MAIN_BINARY
--candidate build/litebird` reports 238 ellipse readings, 173 mended and 0 LOST;
the original 17 and 269 coordinate controls remain exact. Six native pixel
controls are unchanged against main, with 150 pre-existing Chromium differences
on the new page. The C++ suite is
`make -j2 suite SUITE=tests/suites/1300-retained-ellipse.cpp`.

## Open

Saved `roundRect` remains wrong on discarded HTML canvases, so the
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open. No general path or geometry repair is claimed.
