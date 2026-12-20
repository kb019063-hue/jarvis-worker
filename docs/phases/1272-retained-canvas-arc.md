# Phase 1272: arcs on retained canvases

## What was wrong

A saved `arc` closure recorded into an HTML canvas context retained after its
frame was removed; Chromium stopped recording. That own closure also captured
its original context, bypassing receiver validation, ordered numeric conversion
and `IndexSizeError` for negative radii. Phase 1258 left it as the measured
remaining control, not as a general path-repair claim.

## What changed

HTML and offscreen 2D prototypes expose a shared receiver-checked `arc` through
the existing lifetime-safe numeric binding. It converts five numbers in order,
checks for nonfinite narrowed floats and negative radius, then checks HTML
receiver drawing loss. Chromium 158 ignores values that overflow to infinity
and a negative radius that underflows to negative zero; otherwise it throws an
`IndexSizeError` even after document disposal. The optional sixth argument uses
boolean conversion without invoking object coercion. The DOMException prototype
is a traced function capture, allowing an error in the operation's own realm
without retaining or dereferencing a dead Realm. Native arc rendering and the
renderer-only bridge are unchanged; offscreen canvases remain independent.

## Verification

Main is `0af84baba577dbdd36863e2cb9b9a0fa9a0becaf`. Keep its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1272-retained-arc.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1272.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158, main and candidate: **172 readings, 123 mended, 0 LOST, 0 wrong**.
The independent asynchronous Chromium navigation control reports saved/local
HTML false/false and offscreen true/true, with a correctly realm-branded
`IndexSizeError` on a negative radius after navigation. The focused suite covers
adoption in both directions, conversion-time removal, brand/arity/error realms,
function and receiver lifetime, nonfinite and underflowed inputs, direction,
GC reclamation, and documentless offscreen contexts.

The 17 original removed-frame controls, 269 coordinate and 113 coordinate
lifetime readings, and Phase 1251/1258's rect, bezier and quadratic pages all
match Chromium with no LOST. The earlier five-line path control now matches;
`check_1251.py` and `check_1258.py` are updated to demand that, instead of the
former wrong arc. Four native pixel pages remain byte-identical to main, with
0 LOST; the new arc page has 364 pre-existing Chromium differences out of
480000 pixels. The 1258, 1251 and 1169 pages retain 372, 196 and 0 differences.

## Still open

Saved `arcTo`, `ellipse`, and `roundRect` still record after HTML document
disposal; Chromium does not. Other path operations and native geometry are not
claimed fixed. The [task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md)
remains open.

### Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1272.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 arc calls across both interfaces in bounded paths with GC between
batches, candidate source commit `f4630e80a` measured main median 0.082629s,
byte-identical main-copy 0.081283s (-1.63%), candidate 0.092170s (+11.55%).
Median RSS was 35704 KiB for each; every checksum was 80000. The workload's
increase is about 0.12 microseconds per call, including receiver validation and
ordered conversions; this is not a claim of zero overhead.
