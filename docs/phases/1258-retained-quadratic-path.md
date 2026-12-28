# Phase 1258: quadratic paths on retained canvases

## What was wrong

A saved `quadraticCurveTo` on an HTML canvas retained after frame removal
continued recording a native path. The renderer's legacy JS bridge supplied
an own closure capturing its original context, not a shared receiver-checked
operation. Chromium stops recording on the discarded HTML context; offscreen
contexts still draw. The same issue remained after the rect/bezier slice of
Phase 1251.

## What changed

HTML and offscreen 2D prototypes now share the existing realm-safe numeric
CanvasPath operation binding for `quadraticCurveTo`. It checks the receiver and
arity, converts all four unrestricted doubles in order, then checks the
receiver canvas's document-loss state; only HTML contexts participate in that
state. A saved function holds its TypeError prototype through a traced JS edge,
not a native interpreter or its original context. The native geometry and the
renderer-only bridge remain unchanged. Adoption before disposal preserves a
canvas; moving it into a discarded document loses it, and adoption afterward
does not revive it. A saved function from a discarded realm still operates on
a live receiver.

## Verification

Main is `aaa30ff72636cf440bbd431040d009a020de0646`. Keep its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1258-retained-quadratic.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1258.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158, main and candidate: **92 readings, 63 mended, 0 LOST, 0 wrong**.
The independent asynchronous Chromium navigation control reports saved/local
HTML false/false and offscreen true/true. The suite covers navigation, both
directions of adoption, removal during conversion, brand/arity/error realms,
foreign saved functions, retained receivers, GC reclamation, and documentless
offscreen contexts.

The 17 original removed-frame controls, 269 coordinate, 113 coordinate
lifetime, and Phase 1251's 75 rect and 57 bezier readings all match Chromium,
with no LOST. The unchanged five-line other-path control mends quadratic and
retains the wrong HTML `arc`. The older `check_1251.py` assertion is updated
to expect that one remaining wrong control, not the two before this change.
The new native pixel page has 372 existing Chromium differences in 480000 pixels,
zero changed versus main and zero LOST. The Phase 1251 and 1169 pixel pages are
also unchanged against main: 196 and 0 Chromium differences, respectively.

## Still open

Saved `arc` still records after HTML document disposal; Chromium does not.
Other retained path operations, geometry accuracy, and unrelated retained-object
faults are not claimed fixed. The [task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open.

### Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1258.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 quadratic calls across both interfaces in short paths with GC between
batches, candidate source commit `f7500628b` measured main median 0.067613s,
byte-identical main-copy 0.067956s (+0.51%), candidate 0.077263s (+14.27%).
Median RSS was 35636 KiB for each; every checksum was 80000. The workload's
increase is about 0.12 microseconds per call, including receiver validation and
ordered conversions; it is not a claim of zero overhead.

Local checks passed `make test` (1122 engine suites), conformance, JS/DOM/URL/XML
conformance, WPT, `diff-trees`, `diff-xml`, `make fuzz`, and the focused
`make -j2 asan-suite SUITE=tests/suites/1258-retained-quadratic.cpp`. The
updated `tests/canvas/check_1251.py` also passed against the same main binary.
