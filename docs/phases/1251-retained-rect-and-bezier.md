# Phase 1251: retained rect and bezier paths

## What was wrong

An HTML canvas retained after iframe disposal still recorded a saved `rect`.
The original standalone canvas bridge exposed captured-owner closures rather
than shared receiver-checked operations. A rect-only candidate caused one LOST
in Phase 1169's original control: its saved `bezierCurveTo` started a visible
path after the now-suppressed rect. This phase therefore includes that minimal
companion, not all canvas paths.

## What changed

The DOM's HTML and offscreen context prototypes now expose shared `rect` and
`bezierCurveTo`, through the existing lifetime-safe numeric operation binding.
It validates receiver, arity, then converts all four or six unrestricted
numbers in order using the function's TypeError realm. Authored exceptions
retain identity. Only after conversion does it consult the receiver's weakly
observed HTML document lifetime; offscreen contexts are independent. Native
renderer geometry and its standalone bridge are unchanged. The JS function
captures a traced error prototype, not an interpreter, context, or window.
Adoption before disposal preserves the canvas; adoption after does not revive it.

## Verification

Main is `96a50951a59ef9c6549ec6698d1b8020ffba7883`; keep its binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1251-retained-rect.cpp
python3 -m pip install --target build/python Pillow
PYTHONPATH=build/python python3 tests/canvas/check_1251.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158, main and candidate: rect 75 readings, 58 mended, zero LOST;
bezier 57, 40 mended, zero LOST. Both have zero remaining wrong. The original
17 controls, 269 ordinary coordinates and 113 coordinate lifetime readings are
all exact with zero LOST; the prior three-line rect control mends one. Six
historical pages also lose nothing (their existing 0/3/2/184/0/0 disagreements
remain). Browser navigation asks saved and local calls independently for both
interfaces and both operations: HTML false/false, offscreen true/true. The
suite exercises navigation, adoption, removal during conversion, receiver,
error realm and garbage collection. Native pixels are unchanged against main:
1169's page is 480000/480000 exact against Chromium; the new native rect/bezier
page has 196 pre-existing browser differences, zero changed and zero LOST.

## Still open

Saved `arc` and `quadraticCurveTo` still record after removal: Chromium says
false, both main and this phase say true. They are recorded in the continuing
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md),
not waived. Other retained operations and rendering differences are not claimed
fixed.

### Cost

Run alone, one warmup and 11 interleaved measurements on one core:
`python3 tests/canvas/cost_1251.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 rect/bezier pairs across both interfaces (short paths, GC between
batches), measured candidate source commit `9c877b2d1`: main median 0.104497s,
byte-identical main-copy 0.106432s (+1.85%), candidate 0.122895s (+17.61%).
Median RSS was 35444 KiB for all three; checksums were 80000. The added binding
cost is about 0.23 microseconds per pair including both conversions and receiver
checks; this is a workload measurement, not a claim of zero overhead.

Local validation also passed `make test` (1109 suites), conformance, JS, DOM,
URL and XML conformance, WPT, `diff-trees`, `diff-xml`, `make fuzz`, and the
single `make -j2 asan-suite SUITE=tests/suites/1251-retained-rect.cpp`.
