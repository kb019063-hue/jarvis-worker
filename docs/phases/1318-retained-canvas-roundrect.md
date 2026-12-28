# Phase 1318: roundRect on retained canvases

## What was wrong

A saved `roundRect` closure recorded on an HTML canvas after frame disposal,
where Chromium stopped recording. It captured the original context rather than
using its receiver and bypassed receiver/arity checks, ordered conversions,
sequence and dictionary radius conversion, iterator protocol behaviour, and
negative-radius errors. Phase 1300 left it as a measured control, not as a
general retained-path repair.

## What changed

HTML and offscreen 2D prototypes expose `roundRect` through the lifetime-safe
binding (length 4). It validates the receiver and arity before any conversion,
converts `x`, `y`, `width` and `height` in order, then converts the optional
radii argument. Omitted/nullish radii are zero; a primitive is one scalar
corner; an object is asked once for `@@iterator` — nullish means one
DOMPointInit corner, a non-function is a TypeError, and a function is read as a
sequence whose items are converted one by one until `done` (neither a
conversion failure nor the count error closes the iterator). Dictionary
corners convert `w`, `x`, `y` and `z` in that order and use only `x`/`y`.
Counts outside 1..4 throw an operation-realm `RangeError` after the sequence
has been read. Coordinates and radii are narrowed to float before validation:
a non-finite coordinate suppresses a negative-radius error (but not conversion
or count errors), and within the supplied radii a non-finite corner stops the
call silently before a later negative corner is considered, while a finite
negative scalar, X or Y component throws the matching `RangeError`. Only then
is HTML drawing loss consulted; offscreen contexts remain independent. The
TypeError/RangeError prototypes are traced captures, not unsafe pointers to a
disposed realm. DOM contexts no longer expose the renderer's captured-owner
closure; native geometry and the renderer-only bridge are unchanged.

The engine's pre-existing inner-array `[x, y]` corner spelling from Phases
443/454 is retained on both the context and `Path2D` routes. Chromium reads an
array corner as a dictionary with missing `x`/`y` (zero), so three nested-array
readings differ deliberately and are not claimed fixed here.

## Verification

Main was `85b18812ebc906656fc9416cace8c8a724025f41`. Save its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1318-retained-roundrect.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1318.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **308 readings, 229 mended, 0 LOST and 3
wrong**. The three wrong readings are exactly the retained inner-array
spellings above (`html geometry nested array`, `off geometry nested array`,
`radius nested array dictionary`); every lifetime, conversion-order, realm,
iterator, count, non-finite and negative-radius reading matches. A separate
async navigation page checks saved and local HTML operations record nothing,
offscreen both continue, and the saved operation throws a frame-realm
`RangeError`. The C++ suite tests adoption before/after disposal, removal
inside coordinate and radius conversion, brand/arity/error realms, dictionary
`wxyz` order, bad/null/custom iterators (including no close on conversion
failure and reading to `done` before the count error), null prototypes, a
saved foreign function on a live receiver, GC and a documentless offscreen
context. Its navigation test checks retained native state after interpreter
navigation and collection.

The original 17 removed-frame controls, 269 coordinate and 113 lifetime
readings, and Phase 1251/1258/1272/1282/1300's rect, bezier, quadratic, arc,
arcTo and ellipse pages remain exact with no LOST. The seven-line other-path
page now has no wrong readings. The predecessor 1272, 1282 and 1300 checkers
expect the mended `roundRect` control rather than asserting it remains wrong.
Seven native pixel pages are byte-identical to main and have 0 LOST: the new
`roundRect` page has 114 pre-existing Chromium differences out of 480000
pixels; the 1300, 1282, 1272, 1258, 1251 and 1169 pages retain 150, 30, 144,
92, 0 and 0 differences on this main.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1318.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 `roundRect` calls across both interfaces in bounded paths, candidate
measured main median 0.302709s, byte-identical main-copy 0.302524s (-0.06%),
candidate 0.376072s (+24.24%). Median RSS was 35800 KiB for each; every
checksum was 80000. The increase is approximately 0.9 microseconds per call,
including receiver validation, sequence conversion and ordered radius
validation; this is not a claim of zero overhead.

## Still open

Other path operations and native geometry are not claimed fixed. The
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open.
