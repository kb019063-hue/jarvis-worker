# Finding 1272: arc on a discarded canvas

## Wrong

A removed frame's retained HTML canvas context kept recording through its saved
own `arc` closure. The closure also ignored its receiver and did not perform
the operation's ordered conversions or negative-radius exception.

## Change

[Phase 1272](../phases/1272-retained-canvas-arc.md) gives both context prototypes
a shared receiver-checked operation. It validates the narrowed numeric values,
throws a realm-correct DOMException for a negative radius, then consults the
HTML receiver's document-loss state. Offscreen lifetime stays independent.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1272.py --main MAIN_BINARY
--candidate build/litebird` reports 172 arc readings, 123 mended and 0 LOST;
the original 17 and 269 coordinate controls remain exact. Four native pixel
controls are unchanged against main, with 364 pre-existing Chromium differences
on the new page. The C++ suite is
`make -j2 suite SUITE=tests/suites/1272-retained-arc.cpp`.

## Open

Saved `arcTo`, `ellipse`, and `roundRect` remain wrong on discarded HTML
canvases, so the [task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open. No general path or geometry repair is claimed.
