# Finding 1282: arcTo on a discarded canvas

## Wrong

A removed frame's retained HTML context kept recording through its saved own
`arcTo` closure. The closure also captured its context instead of validating
the receiver, and omitted ordered conversions and the negative-radius error.

## Change

[Phase 1282](../phases/1282-retained-canvas-arcto.md) gives both context
prototypes a shared receiver-checked operation. It validates narrowed numeric
values, throws a realm-correct DOMException for negative radii, then checks
HTML receiver document loss. Offscreen lifetime remains independent.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1282.py --main MAIN_BINARY
--candidate build/litebird` reports 160 arcTo readings, 114 mended and 0 LOST;
the original 17 and 269 coordinate controls remain exact. Five native pixel
controls are unchanged against main, with 100 pre-existing Chromium differences
on the new page. The C++ suite is
`make -j2 suite SUITE=tests/suites/1282-retained-arcto.cpp`.

## Open

Saved `ellipse` and `roundRect` remain wrong on discarded HTML canvases, so the
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open. No general path or geometry repair is claimed.
