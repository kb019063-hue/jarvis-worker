# Finding 1258: quadratic curves on a discarded canvas

## Wrong

A saved own `quadraticCurveTo` closure recorded into an HTML canvas context
retained after its iframe was removed, unlike Chromium. Its captured context
also defeated borrowing and ordered WebIDL conversions.

## Change

[Phase 1258](../phases/1258-retained-quadratic-path.md) puts the operation on
both context prototypes and uses the receiver's existing document-loss state
after all four numeric conversions. Offscreen drawing remains independent.

## Evidence

`PYTHONPATH=build/python python3 tests/canvas/check_1258.py --main MAIN_BINARY
--candidate build/litebird` reports 92 readings, 63 mended and 0 LOST; the
original 17 and 269 coordinate controls remain exact. All three native pixel
controls are unchanged against main; the new page has 372 pre-existing
Chromium differences. `make -j2 suite SUITE=tests/suites/1258-retained-quadratic.cpp`
checks lifetime, conversion, navigation, realms and collection.

## Open

Saved `arc` still records after HTML frame disposal, and the
[broader task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
stays open. No general path or geometry repair is claimed.
