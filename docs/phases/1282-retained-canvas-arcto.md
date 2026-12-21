# Phase 1282: arcTo on retained canvases

## What was wrong

A saved `arcTo` closure recorded on an HTML canvas after frame disposal, where
Chromium stopped recording. It captured its original context rather than using
its receiver, and bypassed receiver/arity checks, ordered conversions and
negative-radius errors. Phase 1272 left this as one of three measured remaining
controls, not as a general retained-path repair.

## What changed

HTML and offscreen 2D prototypes expose `arcTo` through the lifetime-safe
numeric binding. It validates the receiver and arity, converts five numbers in
order, then checks their narrowed finite float values and the fifth argument's
radius. A negative radius throws an operation-realm `IndexSizeError`, including
after disposal; nonfinite values suppress the error. Chromium 158 ignores an
input overflowing float to infinity and a negative radius underflowing to
negative zero. Only then is the HTML receiver's document loss consulted.
Offscreen contexts remain independent. The exception prototype is traced by the
function, not an unsafe pointer to a disposed realm. Native geometry and the
renderer-only bridge are unchanged.

## Verification

Main was `b4492495ee7f87ec875dd8d818dc7a41ac3963f4`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1282-retained-arcto.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1282.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **160 readings, 114 mended, 0 LOST and 0
wrong**. A separate async navigation page begins paths before navigation:
saved and local HTML operations record nothing, offscreen both continue, and
the saved operation throws a frame-realm exception. The C++ suite tests
adoption before/after disposal, removal inside conversion, brand/arity/error
realms, null prototypes, saved foreign function on a live receiver, GC and a
documentless offscreen context. Its own navigation test checks the retained
native context after interpreter navigation and collection.

The original 17 removed-frame controls, 269 coordinate and 113 lifetime
readings, and Phase 1251/1258/1272's rect, bezier, quadratic and arc pages
remain exact with no LOST. The seven-line other-path page mends `arcTo` and
leaves only the two cases below. Five native pixel pages are byte-identical to
main and have 0 LOST: the new `arcTo` page has 100 pre-existing Chromium
differences out of 480000 pixels; the 1272, 1258, 1251 and 1169 pages retain
364, 372, 196 and 0 differences. The predecessor 1272 checker now expects the
mended `arcTo` control rather than asserting that it remains wrong.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1282.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 `arcTo` calls across both interfaces in bounded paths, candidate
source commit `821b2af` measured main median 0.052379s, byte-identical main-copy
0.052422s (+0.08%), candidate 0.060102s (+14.74%). Median RSS was 35744 KiB
for each; every checksum was 80000. The increase is approximately 0.10
microseconds per call, including receiver validation and ordered conversions;
this is not a claim of zero overhead.

## Still open

Saved `ellipse` and `roundRect` still record after HTML document disposal;
Chromium does not. Other path operations and native geometry are not claimed
fixed. The [task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open.
