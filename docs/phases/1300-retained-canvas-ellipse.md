# Phase 1300: ellipse on retained canvases

## What was wrong

A saved `ellipse` closure recorded on an HTML canvas after frame disposal,
where Chromium stopped recording. It captured the original context rather than
using its receiver and bypassed receiver/arity checks, ordered conversions and
negative-radius errors. Phase 1282 left it as a measured control, not as a
general retained-path repair.

## What changed

HTML and offscreen 2D prototypes expose `ellipse` through the lifetime-safe
numeric binding. It validates receiver and arity, converts seven numbers in
order, checks that all narrow to finite float values, then checks the major and
minor radii in that order. A negative radius throws an operation-realm
`IndexSizeError`, including after disposal; nonfinite values suppress the
error. Chromium 158 ignores an input overflowing float to infinity and a
negative radius underflowing to negative zero. The optional eighth argument is
converted by truthiness. Only then is the HTML receiver's document loss
consulted. Offscreen contexts remain independent. The exception prototype is
traced by the function, not an unsafe pointer to a disposed realm. Native
geometry and the renderer-only bridge are unchanged.

## Verification

Main was `2b9a8acdf182137ea7c04eea8f82d01a7221969d`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1300-retained-ellipse.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1300.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **238 readings, 173 mended, 0 LOST and 0
wrong**. A separate async navigation page checks saved and local HTML operations
record nothing, offscreen both continue, and the saved operation throws a
frame-realm exception. The C++ suite tests adoption before/after disposal,
removal inside conversion, brand/arity/error realms, null prototypes, saved
foreign function on a live receiver, GC and a documentless offscreen context.
Its navigation test checks retained native state after interpreter navigation
and collection.

The original 17 removed-frame controls, 269 coordinate and 113 lifetime
readings, and Phase 1251/1258/1272/1282's rect, bezier, quadratic, arc and
arcTo pages remain exact with no LOST. The seven-line other-path page mends
`ellipse` and leaves only `roundRect`. Six native pixel pages are byte-identical
to main and have 0 LOST: the new `ellipse` page has 150 pre-existing Chromium
differences out of 480000 pixels; the 1282, 1272, 1258, 1251 and 1169 pages
retain 30, 144, 92, 0 and 0 differences on this main (which includes Phase
1260's antialiasing repair). The predecessor 1272 and 1282 checkers now expect
the mended `ellipse` control rather than asserting it remains wrong.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1300.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 `ellipse` calls across both interfaces in bounded paths, candidate
source commit `9a40ba8` measured main median 0.093668s, byte-identical main-copy
0.092564s (-1.18%), candidate 0.103582s (+10.58%). Median RSS was 35804 KiB
for each; every checksum was 80000. The increase is approximately 0.12
microseconds per call, including receiver validation and ordered conversions;
this is not a claim of zero overhead.

## Still open

Saved `roundRect` still records after HTML document disposal; Chromium does not.
Other path operations and native geometry are not claimed fixed. The
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open.
